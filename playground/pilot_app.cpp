#include <mavsdk/mavsdk.hpp>
#include <mavsdk/plugins/action/action.hpp>
#include <mavsdk/plugins/offboard/offboard.hpp>
#include <mavsdk/plugins/telemetry/telemetry.hpp>
#include <onnxruntime_cxx_api.h>
#include <opencv2/opencv.hpp>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

using namespace mavsdk;
using namespace std::chrono_literals;

struct TargetState
{
    std::mutex mtx;

    bool valid = false;
    float norm_cx = 0.0f;
    float norm_cy = 0.0f;
    float box_area_frac = 0.0f;

    std::chrono::steady_clock::time_point last_seen;
};

TargetState g_target;

// TODO test into state
std::atomic<bool> g_running{true};

cv::Mat receiveFrame(int sock)
{
    uint32_t len_net;

    if (recv(sock, &len_net, sizeof(len_net), MSG_WAITALL) <= 0)
    {
        return {};
    }

    uint32_t len = ntohl(len_net);
    std::vector<uchar> buf(len);
    size_t received = 0;

    while (received < len)
    {
        ssize_t n = recv(sock, buf.data() + received, len - received, 0);
        if (n <= 0)
        {
            return {};
        }

        received += n;
    }

    return cv::imdecode(buf, cv::IMREAD_COLOR);
}

void visionThread()
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in addr{};

    addr.sin_family = AF_INET;
    addr.sin_port = htons(6000);

    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (connect(sock, (sockaddr *)&addr, sizeof(addr)) != 0)
    {
        std::cerr << "[vision] Connect to relay failed\n";
        g_running = false;

        return;
    }

    std::cout << "[vision] Connected to relay\n";

    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "yolo");
    Ort::SessionOptions opts; // TODO update
    Ort::Session session(env, "models/yolov8n.onnx", opts);

    Ort::AllocatorWithDefaultOptions allocator;

    auto input_name = session.GetInputNameAllocated(0, allocator);
    auto output_name = session.GetOutputNameAllocated(0, allocator);

    const char *input_names[] = {input_name.get()};
    const char *output_names[] = {output_name.get()};

    const int IN_W = 640, IN_H = 640;
    const int PERSON_CLASS = 0;
    const float CONF_THRESHOLD = 0.4f; // TODO

    while (g_running)
    {
        cv::Mat frame = receiveFrame(sock);

        if (frame.empty())
        {
            std::cerr << "[vision] Frame receive failed, stopping\n";
            g_running = false;

            break;
        }

        cv::Mat resized;
        cv::resize(frame, resized, {IN_W, IN_H});
        cv::cvtColor(resized, resized, cv::COLOR_BGR2RGB);

        resized.convertTo(resized, CV_32F, 1.0 / 255);

        std::vector<float> input_tensor(3 * IN_H * IN_W);

        for (int c = 0; c < 3; c++)
        {
            for (int y = 0; y < IN_H; y++)
            {
                for (int x = 0; x < IN_W; x++)
                {
                    input_tensor[c * IN_H * IN_W + y * IN_W + x] = resized.at<cv::Vec3f>(y, x)[c];
                }
            }
        }

        std::array<int64_t, 4> shape{1, 3, IN_H, IN_W};

        auto mem_info = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);

        Ort::Value input = Ort::Value::CreateTensor<float>(mem_info, input_tensor.data(), input_tensor.size(), shape.data(), shape.size());

        auto output = session.Run(Ort::RunOptions{nullptr}, input_names, &input, 1, output_names, 1);

        float *out_data = output[0].GetTensorMutableData<float>();
        auto out_shape = output[0].GetTensorTypeAndShapeInfo().GetShape();
        int num_boxes = out_shape[2];

        float scale_x = (float)frame.cols / IN_W;
        float scale_y = (float)frame.rows / IN_H;

        float best_conf = CONF_THRESHOLD;
        cv::Rect best_box;

        bool found = false;

        for (int i = 0; i < num_boxes; i++)
        {
            float conf = out_data[(4 + PERSON_CLASS) * num_boxes + i];

            if (conf > best_conf)
            {
                float cx = out_data[0 * num_boxes + i];
                float cy = out_data[1 * num_boxes + i];
                float w = out_data[2 * num_boxes + i];
                float h = out_data[3 * num_boxes + i];

                best_box = cv::Rect((cx - w / 2) * scale_x, (cy - h / 2) * scale_y, w * scale_x, h * scale_y);
                best_conf = conf;

                found = true;
            }
        }

        {
            std::lock_guard<std::mutex> lock(g_target.mtx);
            if (found)
            {
                float box_cx = best_box.x + best_box.width / 2.0f;
                float box_cy = best_box.y + best_box.height / 2.0f;

                g_target.norm_cx = (box_cx - frame.cols / 2.0f) / (frame.cols / 2.0f);
                g_target.norm_cy = (box_cy - frame.rows / 2.0f) / (frame.rows / 2.0f);
                g_target.box_area_frac = (float)(best_box.width * best_box.height) / (frame.cols * frame.rows);
                g_target.valid = true;
                g_target.last_seen = std::chrono::steady_clock::now();
            }
            else
            {
                g_target.valid = false;
            }
        }

        if (found)
        {
            cv::rectangle(frame, best_box, {0, 255, 0}, 2);
            cv::putText(frame, "person", best_box.tl(), cv::FONT_HERSHEY_SIMPLEX, 0.6, {0, 255, 0}, 2);
        }

        cv::imshow("Pilot view", frame);

        if (cv::waitKey(1) == 'q')
        {
            g_running = false;
            break;
        }
    }

    close(sock);
}

int main()
{
    Mavsdk mavsdk{Mavsdk::Configuration{ComponentType::GroundStation}};

    if (mavsdk.add_any_connection("udpin://0.0.0.0:14550") != ConnectionResult::Success)
    {
        std::cerr << "Connection failed\n";
        return 1;
    }

    auto system = mavsdk.first_autopilot(10.0);
    if (!system)
    {
        std::cerr << "No autopilot found\n";

        return 1;
    }

    auto action = Action{system.value()};
    auto offboard = Offboard{system.value()};
    auto telemetry = Telemetry{system.value()};

    std::cout << "Waiting for position...\n";

    while (true)
    {
        auto health = telemetry.health();
        if (health.is_global_position_ok && health.is_home_position_ok)
        {
            break;
        }

        std::this_thread::sleep_for(1s);
    }

    const float target_alt = 5.0f;
    action.set_takeoff_altitude(target_alt);

    std::cout << "arming\n";
    action.arm();

    std::cout << "taking off\n";
    action.takeoff();

    std::this_thread::sleep_for(8s);

    std::thread vision(visionThread);

    offboard.set_velocity_body({0.0f, 0.0f, 0.0f, 0.0f});
    if (offboard.start() != Offboard::Result::Success)
    {
        std::cerr << "Offboard start failed\n";
        g_running = false;
        vision.join();
        action.land();
        return 1;
    }

    const float YAW_GAIN = 40.0f;
    const float FORWARD_SPEED = 1.5f;
    const float MAX_AREA_FRAC = 0.15f;
    const auto LOST_TARGET_TIMEOUT = 2s;

    while (g_running)
    {
        bool have_target;
        float norm_cx, area_frac;

        std::chrono::steady_clock::time_point last_seen;
        {
            std::lock_guard<std::mutex> lock(g_target.mtx);

            have_target = g_target.valid;
            norm_cx = g_target.norm_cx;
            area_frac = g_target.box_area_frac;
            last_seen = g_target.last_seen;
        }

        bool target_fresh = have_target &&
                            (std::chrono::steady_clock::now() - last_seen) < LOST_TARGET_TIMEOUT;

        if (target_fresh)
        {
            float yaw_rate = norm_cx * YAW_GAIN;
            float forward = (area_frac < MAX_AREA_FRAC) ? FORWARD_SPEED : 0.0f;

            offboard.set_velocity_body({forward, 0.0f, 0.0f, yaw_rate});
        }
        else
        {
            offboard.set_velocity_body({0.0f, 0.0f, 0.0f, 0.0f});
        }

        std::this_thread::sleep_for(100ms);
    }

    offboard.stop();

    std::cout << "landing\n";
    action.land();

    vision.join();

    return 0;
}