#include "navigation.h"
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

using namespace mavsdk;
using namespace std::chrono_literals;

void runControlLoop(SharedState &state, Action &action, Offboard &offboard, Telemetry &telemetry)
{
    const float target_alt = 5.0f;
    const float down = -target_alt;
    const float ANGULAR_SPEED = 0.3f;

    auto search_start_time = std::chrono::steady_clock::now();

    TaskType last_type = TaskType::SEARCH;

    while (state.running)
    {
        Task task;
        {
            std::lock_guard<std::mutex> lock(state.task.mtx);
            task = state.task.current;
        }

        if (task.type != last_type)
        {
            auto pv = telemetry.position_velocity_ned();

            if (task.type == TaskType::SEARCH)
            {
                std::lock_guard<std::mutex> lock(state.task.mtx);

                state.task.current.center_north = pv.position.north_m;
                state.task.current.center_east = pv.position.east_m;

                task = state.task.current;

                search_start_time = std::chrono::steady_clock::now();
            }

            last_type = task.type;
        }

        float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - search_start_time).count();
        float angle = ANGULAR_SPEED * elapsed;

        switch (task.type)
        {
        case TaskType::HOLD:
        {
            offboard.set_position_ned({task.goto_north, task.goto_east, down, 0.0f});
            break;
        }

        case TaskType::SEARCH:
        {
            float north = task.center_north + task.radius * std::cos(angle);
            float east = task.center_east + task.radius * std::sin(angle);
            float yaw_deg = std::atan2(std::cos(angle), -std::sin(angle)) * 180.0f / M_PI;

            offboard.set_position_ned({north, east, down, yaw_deg});

            break;
        }

        case TaskType::GOTO:
        {
            offboard.set_position_ned({task.goto_north, task.goto_east, down, 0.0f});

            auto pv = telemetry.position_velocity_ned();
            float dn = pv.position.north_m - task.goto_north;
            float de = pv.position.east_m - task.goto_east;

            if (std::sqrt(dn * dn + de * de) < 0.5f)
            {
                std::lock_guard<std::mutex> lock(state.task.mtx);
                state.task.current = Task{TaskType::SEARCH, task.goto_north, task.goto_east, 10.0f, -1, 0, 0};
            }

            break;
        }

        case TaskType::ORBIT_TARGET:
        {
            bool have_target = false;

            {
                std::lock_guard<std::mutex> lock(state.targets.mtx);

                for (auto &t : state.targets.tracks)
                {
                    if (t.id == task.target_id)
                    {
                        have_target = true;

                        break;
                    }
                }
            }

            if (have_target)
            {
                float north = task.center_north + task.radius * std::cos(angle);
                float east = task.center_east + task.radius * std::sin(angle);
                float yaw_to_center = std::atan2(task.center_east - east, task.center_north - north) * 180.0f / M_PI;

                offboard.set_position_ned({north, east, down, yaw_to_center});
            }
            else
            {
                std::cout << "[task] Target with id=" << task.target_id << " lost\n";

                offboard.set_velocity_body({0, 0, 0, 0});
            }

            break;
        }
        }

        {
            std::lock_guard<std::mutex> lock(state.gyro.mtx);
            if (state.gyro.valid)
            {
                auto age = std::chrono::steady_clock::now() - state.gyro.latest.last_update;
                bool stale = age > 500ms;

                float mag = std::sqrt(state.gyro.latest.dx * state.gyro.latest.dx +
                                      state.gyro.latest.dy * state.gyro.latest.dy +
                                      state.gyro.latest.dz * state.gyro.latest.dz);

                const float SPIN_LIMIT = 3.0f;

                if (stale)
                {

                    std::cout << "[gyro] link stale, flagging fault\n";
                }

                else if (task.type != TaskType::HOLD && mag > SPIN_LIMIT)
                {
                    std::cout << "[safety] excessive rate detected (" << mag << "), holding\n"
                              << "dx: " << state.gyro.latest.dx << " "
                              << "dy: " << state.gyro.latest.dy << " "
                              << "dx: " << state.gyro.latest.dz << std::endl;

                    {
                        std::lock_guard<std::mutex> lock(state.task.mtx);
                        state.task.current.type = TaskType::HOLD;
                    }
                }
            }
            else
            {
                std::cout << "[gyro] no signal\n";
            }
        }

        std::this_thread::sleep_for(100ms);
    }
}