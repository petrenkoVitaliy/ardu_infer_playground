#include <mavsdk/mavsdk.hpp>
#include <mavsdk/plugins/action/action.hpp>
#include <mavsdk/plugins/offboard/offboard.hpp>
#include <mavsdk/plugins/telemetry/telemetry.hpp>
#include <chrono>
#include <iostream>
#include <thread>

using namespace mavsdk;
using namespace std::chrono_literals;

int main()
{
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
            break;
        std::this_thread::sleep_for(1s);
    }

    const float target_alt = 5.0f;

    action.set_takeoff_altitude(target_alt);

    std::cout << "Arming...\n";
    action.arm();

    std::cout << "Taking off...\n";
    action.takeoff();
    std::this_thread::sleep_for(8s);

    const float down = -target_alt;

    offboard.set_position_ned({0.0f, 0.0f, down, 0.0f});
    if (offboard.start() != Offboard::Result::Success)
    {
        std::cerr << "Offboard start failed\n";
        action.land();
        return 1;
    }
    std::cout << "Offboard started\n";

    auto distance = [](const Telemetry::PositionNed &a, float north, float east, float down)
    {
        float dn = a.north_m - north;
        float de = a.east_m - east;
        float dd = a.down_m - down;
        return std::sqrt(dn * dn + de * de + dd * dd);
    };

    auto fly_to = [&](float north, float east, const std::string &label)
    {
        std::cout << "-> " << label << "\n";
        const auto start_time = std::chrono::steady_clock::now();
        const auto timeout = 15s;
        const float tolerance = 0.3f;

        while (std::chrono::steady_clock::now() - start_time < timeout)
        {
            offboard.set_position_ned({north, east, down, 0.0f});

            auto pv = telemetry.position_velocity_ned();
            if (distance(pv.position, north, east, down) < tolerance)
            {
                std::cout << "   досягнуто (" << label << ")\n";
                break;
            }
            std::this_thread::sleep_for(200ms);
        }
    };
    fly_to(2.0f, 0.0f, "2м forw");
    fly_to(2.0f, 2.0f, "2м right");
    fly_to(0.0f, 2.0f, "2м back");
    fly_to(0.0f, 0.0f, "2м left");

    offboard.stop();

    std::cout << "Landing...\n";
    action.land();

    return 0;
}