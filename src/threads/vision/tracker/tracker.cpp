#include "tracker.h"

namespace
{
    cv::Rect predictBox(const Track &t)
    {
        cv::Rect predicted = t.box;
        predicted.x += (int)std::round(t.velocity.x);
        predicted.y += (int)std::round(t.velocity.y);
        return predicted;
    }
}

std::vector<Track> IOUTracker::update(const std::vector<Detection> &detections)
{
    std::vector<bool> matched(detections.size(), false);

    for (auto &track : tracks_)
    {
        cv::Rect predicted = predictBox(track);

        float best_iou = 0.3f;
        int best_idx = -1;

        for (size_t i = 0; i < detections.size(); i++)
        {
            if (matched[i])
                continue;

            float iou = computeIoU(predicted, detections[i].box);
            if (iou > best_iou)
            {
                best_iou = iou;
                best_idx = (int)i;
            }
        }

        if (best_idx >= 0)
        {
            cv::Point2f old_center(track.box.x + track.box.width / 2.0f,
                                   track.box.y + track.box.height / 2.0f);
            cv::Point2f new_center(detections[best_idx].box.x + detections[best_idx].box.width / 2.0f,
                                   detections[best_idx].box.y + detections[best_idx].box.height / 2.0f);

            cv::Point2f instantaneous = new_center - old_center;
            track.velocity = 0.6f * instantaneous + 0.4f * track.velocity;

            track.box = detections[best_idx].box;
            track.frames_since_seen = 0;
            track.hit_streak++;
            matched[best_idx] = true;
        }
        else
        {
            track.frames_since_seen++;
            track.hit_streak = 0;
        }
    }

    for (size_t i = 0; i < detections.size(); i++)
    {
        if (!matched[i])
        {
            tracks_.push_back({next_id_++, detections[i].box, 0, {0, 0}, 1});
        }
    }

    std::erase_if(tracks_, [](const Track &t)
                  { return t.frames_since_seen > 2; });

    return tracks_;
}

float IOUTracker::computeIoU(const cv::Rect &a, const cv::Rect &b)
{
    int inter_area = (a & b).area();
    int union_area = a.area() + b.area() - inter_area;
    return union_area > 0 ? (float)inter_area / union_area : 0.0f;
}