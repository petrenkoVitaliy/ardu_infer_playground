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
    HOLD,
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
    cv::Point2f velocity{0, 0};
    int hit_streak = 0;
};

struct TrackedTargets
{
    std::mutex mtx;
    std::vector<Track> tracks;
    std::chrono::steady_clock::time_point last_update;
};

struct GyroSample
{
    float dx = 0, dy = 0, dz = 0;

    std::chrono::steady_clock::time_point last_update;
};

struct GyroManager
{
    std::mutex mtx;
    GyroSample latest;
    bool valid = false;
};

struct SharedState
{
    TaskManager task;
    TrackedTargets targets;
    GyroManager gyro;

    std::atomic<bool> running{true};
};