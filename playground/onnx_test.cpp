#include <onnxruntime_cxx_api.h>
#include <opencv2/opencv.hpp>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <iostream>
#include <vector>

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

int main()
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(6000);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (connect(sock, (sockaddr *)&addr, sizeof(addr)) != 0)
    {
        std::cerr << "connect failed \n";
        return 1;
    }

    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "yolo");
    Ort::SessionOptions opts;
    Ort::Session session(env, "models/yolov8n.onnx", opts);

    Ort::AllocatorWithDefaultOptions allocator;
    auto input_name = session.GetInputNameAllocated(0, allocator);
    auto output_name = session.GetOutputNameAllocated(0, allocator);
    const char *input_names[] = {input_name.get()};
    const char *output_names[] = {output_name.get()};

    const int IN_W = 640, IN_H = 640;

    while (true)
    {
        cv::Mat frame = receiveFrame(sock);
        if (frame.empty())
        {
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
        int num_boxes = out_shape[2]; // 8400

        float scale_x = (float)frame.cols / IN_W;
        float scale_y = (float)frame.rows / IN_H;
        const int PERSON_CLASS = 0;

        float best_conf = 0.4f;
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

        if (found)
        {
            cv::rectangle(frame, best_box, {0, 255, 0}, 2);
            cv::putText(frame, "person", best_box.tl(), cv::FONT_HERSHEY_SIMPLEX, 0.6, {0, 255, 0}, 2);
        }

        cv::imshow("Camera:", frame);
        if (cv::waitKey(1) == 'q')
            break;
    }
}