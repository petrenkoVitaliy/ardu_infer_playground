#include <gz/transport/Node.hh>
#include <gz/msgs/image.pb.h>
#include <opencv2/opencv.hpp>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <iostream>
#include <mutex>

int client_fd = -1;
std::mutex mtx;

void onImage(const gz::msgs::Image &msg)
{
    cv::Mat frame(msg.height(), msg.width(), CV_8UC3,
                  const_cast<char *>(msg.data().data()));
    cv::Mat bgr;
    cv::cvtColor(frame, bgr, cv::COLOR_RGB2BGR);

    std::vector<uchar> buf;
    cv::imencode(".jpg", bgr, buf, {cv::IMWRITE_JPEG_QUALITY, 80});

    std::lock_guard<std::mutex> lock(mtx);
    if (client_fd < 0)
    {
        return;
    }

    uint32_t len = htonl(buf.size());
    if (send(client_fd, &len, sizeof(len), MSG_NOSIGNAL) <= 0)
    {
        client_fd = -1;
        return;
    }
    send(client_fd, buf.data(), buf.size(), MSG_NOSIGNAL);
}

int main()
{
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(6000);
    bind(server_fd, (sockaddr *)&addr, sizeof(addr));
    listen(server_fd, 1);

    gz::transport::Node node;
    std::string topic = "/world/iris_runway/model/iris_with_gimbal/model/gimbal/link/pitch_link/sensor/camera/image";

    node.Subscribe(topic, onImage);

    std::cout << "Relay listening on :6000, waiting for host client...\n";

    while (true)
    {
        int fd = accept(server_fd, nullptr, nullptr);
        std::lock_guard<std::mutex> lock(mtx);
        client_fd = fd;

        std::cout << "Host client connected\n";
    }
}