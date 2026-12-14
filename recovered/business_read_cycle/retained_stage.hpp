#pragma once
#include "retained_cycle.hpp"
#include "retained_draw.hpp"
namespace neptune::business_read_cycle {
struct RetainedStageParameters {
    float limit,minimum_distance,screen_fraction;
    RetainedDrawParameters drawing;
};
struct RetainedStageResult {
    RetainedTargetPosition target;
    RetainedTargetDecision held{RetainedTargetRoute::after_selection,0,0,0,0,0,0};
    //63C1C retains the pre-elevation target in XMM13/14/12. The later
    //candidate seed uses target.point, but distance/body tests use this point.
    std::array<float,3> unraised_point{};
    bool trajectory=false;
};
// Continuous [62ED1,63E40), including the original disabled cleanup branch.
// The caller supplies its actual frame parameters; no independent defaults,
// duplicate owners, or original executable code are used.
RetainedStageResult retained_stage(RetainedCycleContext&,const ActorDrawState&,
    const RetainedStageParameters&,RetainedDrawContext&);
}
