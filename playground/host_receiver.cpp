#include <opencv2/opencv.hpp>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <iostream>
#include <vector>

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

    std::cout << "connected to relay\n";

    while (true)
    {
        uint32_t len_net;

        if (recv(sock, &len_net, sizeof(len_net), MSG_WAITALL) <= 0)
        {
            break;
        }

        uint32_t len = ntohl(len_net);

        std::vector<uchar> buf(len);
        size_t received = 0;

        while (received < len)
        {
            ssize_t n = recv(sock, buf.data() + received, len - received, 0);
            if (n <= 0)
                return 1;
            received += n;
        }

        cv::Mat frame = cv::imdecode(buf, cv::IMREAD_COLOR);

        if (!frame.empty())
        {
            cv::imshow("Camera:", frame);

            if (cv::waitKey(1) == 'q')
            {
                break;
            }
        }
    }
}