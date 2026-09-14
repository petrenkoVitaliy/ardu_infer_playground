#pragma once

#include "shared_state.h"
#include <vector>

class IOUTracker
{
private:
    float computeIoU(const cv::Rect &a, const cv::Rect &b);

    std::vector<Track> tracks_;
    int next_id_ = 0;

public:
    std::vector<Track> update(const std::vector<Detection> &detections);
};