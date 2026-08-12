#include "net_utils.h"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <iostream>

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