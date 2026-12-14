#pragma once
#include "../startup_environment/startup_environment.hpp"
#include <atomic>

namespace neptune::startup_local {
struct TargetActivation {
    std::uint8_t& mode;                     //28EFF3
    std::uint8_t& native_window;            //2E8201
    std::atomic<std::uint8_t>& active;      //2E8203, render/producer/radar
};
// Original mode1 continuation AFTER successful6A924: mode=1 -> persist
// last_gamename -> native_window=0 -> active=1. Registry failure is ignored.
// All target initialization and producer binding must precede this call;
// this publication neither discovers a target nor manufactures preparation.
void activate_mode1(TargetActivation,const recovered::StartupEnvironment&);
}
