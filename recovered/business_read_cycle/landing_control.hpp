#pragma once
#include "aim_controller.hpp"
#include "landing_candidates.hpp"
#include "retained_target.hpp"
namespace neptune::business_read_cycle {
struct LandingControlState {
    std::uint64_t last_stamp; //2CA4D0
    std::int64_t last_milliseconds; //2CA4D8
    std::uint8_t stalled; //2CA4E0
    float last_error; //2CA4E4
    std::uint8_t inverted; //2CA4E8
};
struct LandingControlContext {
    LandingControlState& state;
    AimControllerContext& common;
    frame_reads::Selection& selection;
    ui::interaction::Keys& keys;
};
// [65B5C,65F9C); uses the original20ms/100%/two-unit/85-degree constants.
// Returns the frame's controller-used byte (R12B); shares pending/rotation/clock
// with4599C. Disabled target cleanup65F37 belongs to prepare_retained_target.
std::uint8_t control_landing(const LandingSolution&,std::int8_t preview_kind,
    const RetainedTargetDecision& held,std::uint8_t controller_used,LandingControlContext&);
}
