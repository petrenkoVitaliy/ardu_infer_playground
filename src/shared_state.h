#pragma once

#include <atomic>
#include <chrono>
#include <mutex>
#include <opencv2/opencv.hpp>
#include <vector>

enum class TaskType
{
    SEARCH,
    GOTO,
    ORBIT_TARGET,
    CUSTOM_CIRCLE
};

struct Task
{
    TaskType type = TaskType::SEARCH;

    float center_north = 0.0f;
    float center_east = 0.0f;

    float radius = 10.0f;

    int target_id = -1;

    float goto_north = 0.0f;
    float goto_east = 0.0f;
};

struct TaskManager
{
    std::mutex mtx;
    Task current;
};

struct Detection
{
    cv::Rect box;
    float conf;
};

struct Track
{
    int id;
    cv::Rect box;
    int frames_since_seen;
};

struct TrackedTargets
{
    std::mutex mtx;
    std::vector<Track> tracks;
    std::chrono::steady_clock::time_point last_update;
};

struct SharedState
{
    TaskManager task;
    TrackedTargets targets;

    std::atomic<bool> running{true};
};