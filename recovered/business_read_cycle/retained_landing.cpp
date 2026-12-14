#include "retained_landing.hpp"
#include <bit>
namespace neptune::business_read_cycle {
RetainedStageResult retained_landing(RetainedCycleContext& cycling,const ActorDrawState& actors,
    const RetainedStageParameters& parameters,RetainedDrawContext& drawing,LandingFlowContext& flow,
    LandingControlContext& control,float& best_score,std::uint8_t& controller_used){
    auto result=retained_stage(cycling,actors,parameters,drawing);
    if(result.trajectory){
        const auto color=retained_target_color(drawing.selection);
        landing_flow(result.target.point,result.unraised_point,cycling.selected.position,color,best_score,flow);
        controller_used=control_landing(flow.solution,result.target.preview_kind,result.held,controller_used,control);
    }else if(!controller_used){
        control.common.state.last_world_time=std::bit_cast<float>(control.common.frame.world.fallback_count);
    }
    return result;
}
}
