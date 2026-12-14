#pragma once
#include "retained_stage.hpp"
#include "landing_flow.hpp"
#include "landing_control.hpp"
namespace neptune::business_read_cycle {
// [62ED1,65F9C), using one retained decision and the existing controller state.
// The disabled/no-preview branch must not consume a stale landing solution.
RetainedStageResult retained_landing(RetainedCycleContext&,const ActorDrawState&,
    const RetainedStageParameters&,RetainedDrawContext&,LandingFlowContext&,
    LandingControlContext&,float& best_score,std::uint8_t& controller_used);
}
