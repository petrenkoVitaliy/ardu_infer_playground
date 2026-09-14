#include "vision.h"
#include "tracker/tracker.h"
#include <onnxruntime_cxx_api.h>
#include <iostream>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

const int PERSON_CLASS = 0;

// -1 -> error
int connectToRelay(int port)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in addr{};

    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (connect(sock, (sockaddr *)&addr, sizeof(addr)) != 0)
    {
        std::cerr << "[net] Connect to relay failed\n";
        close(sock);

        return -1;
    }

    return sock;
}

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

void visionThread(SharedState &state)
{
    int sock = connectToRelay(6000);
    if (sock < 0)
    {
        state.running = false;
        return;
    }

    std::cout << "[vision] Connected to relay\n";

    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "yolo");
    Ort::SessionOptions opts;
    Ort::Session session(env, "models/yolov8n.onnx", opts);
    Ort::AllocatorWithDefaultOptions allocator;

    auto input_name = session.GetInputNameAllocated(0, allocator);
    auto output_name = session.GetOutputNameAllocated(0, allocator);

    const char *input_names[] = {input_name.get()};
    const char *output_names[] = {output_name.get()};

    const int IN_W = 640, IN_H = 640;
    const float CONF_THRESHOLD = 0.4f;

    IOUTracker tracker;

    while (state.running)
    {
        cv::Mat frame = receiveFrame(sock);

        if (frame.empty())
        {
            std::cerr << "[vision] Frame receive failed, stopping\n";
            state.running = false;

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

        std::vector<cv::Rect> boxes_for_nms;
        std::vector<float> confs_for_nms;

        for (int i = 0; i < num_boxes; i++)
        {
            float conf = out_data[(4 + PERSON_CLASS) * num_boxes + i];

            if (conf > CONF_THRESHOLD)
            {
                float cx = out_data[0 * num_boxes + i];
                float cy = out_data[1 * num_boxes + i];
                float w = out_data[2 * num_boxes + i];
                float h = out_data[3 * num_boxes + i];

                boxes_for_nms.push_back(cv::Rect((cx - w / 2) * scale_x, (cy - h / 2) * scale_y, w * scale_x, h * scale_y));
                confs_for_nms.push_back(conf);
            }
        }

        std::vector<int> nms_idx;
        cv::dnn::NMSBoxes(boxes_for_nms, confs_for_nms, CONF_THRESHOLD, 0.45f, nms_idx);

        std::vector<Detection> raw_detections;
        for (int idx : nms_idx)
        {
            raw_detections.push_back({boxes_for_nms[idx], confs_for_nms[idx]});
        }

        auto tracks = tracker.update(raw_detections);

        {
            std::lock_guard<std::mutex> lock(state.targets.mtx);
            state.targets.tracks = tracks;
            state.targets.last_update = std::chrono::steady_clock::now();
        }

        for (auto &t : tracks)
        {
            cv::rectangle(frame, t.box, {0, 255, 0}, 2);
            cv::putText(frame, "id=" + std::to_string(t.id), t.box.tl(),
                        cv::FONT_HERSHEY_SIMPLEX, 0.6, {0, 255, 0}, 2);
        }

        cv::imshow("Pilot view", frame);
        if (cv::waitKey(1) == 'q')
        {
            state.running = false;
            break;
        }
    }

    close(sock);
}