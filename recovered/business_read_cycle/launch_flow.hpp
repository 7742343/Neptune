#pragma once
#include "launch_search.hpp"
#include "recoil_compensation.hpp"
namespace neptune::business_read_cycle {
struct LaunchFlowContext {
    LaunchPreviewContext& preview;
    DirectLaunchDisplayState& display;
    LaunchSearchRetention& retention;
    LaunchSearchState& search;
    RecoilCompensationState& recoil;
    const std::uint8_t &ready_snapshot,&allow_selected;
    const std::array<float,2>& scalars;
    const std::uint32_t& language;
};
// Continuous [5F2C7,62D9F). The display exit6032C returns to5F395:
// preparation therefore runs after either direct-launch branch, not only
// when the direct gate fails. Frame targetXY remains the caller's stack input.
void launch_flow(LaunchFlowContext&);
}
