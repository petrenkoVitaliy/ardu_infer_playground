#include "shared_state.h"
#include "threads/vision/vision.h"
#include "threads/tui/tui.h"
#include "threads/navigation/navigation.h"
#include "threads/gyro_link/gyro_link.h"

#include <mavsdk/mavsdk.hpp>
#include <chrono>
#include <iostream>
#include <thread>

using namespace mavsdk;
using namespace std::chrono_literals;

int main()
{
    SharedState state;

    Mavsdk mavsdk{Mavsdk::Configuration{ComponentType::GroundStation}};

    if (mavsdk.add_any_connection("udpin://0.0.0.0:14550") != ConnectionResult::Success)
    {
        std::cerr << "Connection failed\n";
        return 1;
    }

    auto system = mavsdk.first_autopilot(10.0);
    if (!system)
    {
        std::cerr << "No autopilot found\n";
        return 1;
    }

    auto action = Action{system.value()};
    auto offboard = Offboard{system.value()};
    auto telemetry = Telemetry{system.value()};

    std::cout << "Waiting for position...\n";

    while (true)
    {
        auto health = telemetry.health();

        if (health.is_global_position_ok && health.is_home_position_ok)
        {
            break;
        }

        std::this_thread::sleep_for(1s);
    }

    action.set_takeoff_altitude(5.0f);
    action.arm();
    action.takeoff();

    std::this_thread::sleep_for(8s);

    {
        std::lock_guard<std::mutex> lock(state.task.mtx);
        state.task.current = Task{TaskType::SEARCH, 0.0f, 0.0f, 10.0f, -1, 0.0f, 0.0f};
    }

    std::thread vision(visionThread, std::ref(state));
    std::thread cmd(commandThread, std::ref(state));
    std::thread gyro(gyroLinkThread, std::ref(state), std::string("/dev/ttyUSB0"), 115200);

    offboard.set_position_ned({0.0f, 0.0f, -5.0f, 0.0f});
    if (offboard.start() != Offboard::Result::Success)
    {
        std::cerr << "Offboard start failed\n";
        state.running = false;

        vision.join();
        cmd.join();
        gyro.join();
        action.land();

        return 1;
    }

    std::cout << "Offboard started. [task] SEARCH.\n";

    runControlLoop(state, action, offboard, telemetry);

    offboard.stop();

    std::cout << "Landing...\n";
    action.land();

    vision.join();
    cmd.join();

    return 0;
}