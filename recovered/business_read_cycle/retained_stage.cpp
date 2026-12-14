#include "retained_stage.hpp"
namespace neptune::business_read_cycle {
RetainedStageResult retained_stage(RetainedCycleContext& c,const ActorDrawState& actors,
    const RetainedStageParameters& p,RetainedDrawContext& drawing){
    RetainedStageResult result;
    result.held=prepare_retained_target(c.shared);
    const auto& keys=result.held;
    if(keys.route==RetainedTargetRoute::after_selection)return result;
    result.target=select_retained_position(c.shared,keys,p.limit,actors);
    cycle_retained_target(c,keys,result.target,p.minimum_distance,p.screen_fraction);
    if(result.target.preview_kind>=0)result.unraised_point=result.target.point;
    result.trajectory=draw_retained_target(result.target,p.drawing,drawing);
    return result;
}
}
