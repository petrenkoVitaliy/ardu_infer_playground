#include "tracker.h"

std::vector<Track> IOUTracker::update(const std::vector<Detection> &detections)
{
    std::vector<bool> matched(detections.size(), false);

    for (auto &track : tracks_)
    {
        float best_iou = 0.3f;
        int best_idx = -1;

        for (size_t i = 0; i < detections.size(); i++)
        {
            if (matched[i])
            {
                continue;
            }

            float iou = computeIoU(track.box, detections[i].box);
            if (iou > best_iou)
            {
                best_iou = iou;
                best_idx = (int)i;
            }
        }

        if (best_idx >= 0)
        {
            track.box = detections[best_idx].box;
            track.frames_since_seen = 0;
            matched[best_idx] = true;
        }
        else
        {
            track.frames_since_seen++;
        }
    }

    for (size_t i = 0; i < detections.size(); i++)
    {
        if (!matched[i])
        {
            tracks_.push_back({next_id_++, detections[i].box, 0});
        }
    }

    tracks_.erase(std::remove_if(tracks_.begin(), tracks_.end(),
                                 [](const Track &t)
                                 { return t.frames_since_seen > 10; }),
                  tracks_.end());

    return tracks_;
}

float IOUTracker::computeIoU(const cv::Rect &a, const cv::Rect &b)
{
    int inter_area = (a & b).area();
    int union_area = a.area() + b.area() - inter_area;
    return union_area > 0 ? (float)inter_area / union_area : 0.0f;
}