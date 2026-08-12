#pragma once

#include <opencv2/opencv.hpp>

// -1 -> error
int connectToRelay(int port = 6000);

cv::Mat receiveFrame(int sock);