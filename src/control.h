#pragma once

#include "shared_state.h"
#include <mavsdk/plugins/action/action.hpp>
#include <mavsdk/plugins/offboard/offboard.hpp>
#include <mavsdk/plugins/telemetry/telemetry.hpp>

void runControlLoop(SharedState &state, mavsdk::Action &action,
                    mavsdk::Offboard &offboard, mavsdk::Telemetry &telemetry);