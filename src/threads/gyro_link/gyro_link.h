#pragma once
#include "shared_state.h"

void gyroLinkThread(SharedState &state, const std::string &port, int baud = 115200);