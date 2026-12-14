#pragma once
#include "final_target.hpp"
namespace neptune::business_read_cycle {
struct AimPredictionState {float vertical_compensation;}; //2A7584
struct AimSmoothingState {std::int64_t transition_ticks;}; //2C3FB0
struct AimBallisticContext {
    const ObjectState& object;
    const ObjectViewState& view;
    const object_names::Entry& metadata; //canonical FrameEntry.metadata
    const MotionHistory& motion; //canonical target motion287780
    AimPredictionState& state;
};
float ballistic_speed(const ObjectState&,float); //43558
float ballistic_drop(const ObjectState&,const AimVector&,const AimVector&,float* time); //478A4
float predict_ballistic_target(AimVector&,const AimVector&,AimBallisticContext&); //4563C
float normalize_aim_angle(float); //4542C, original asymmetric -360..360 loops
float aim_smoothing_scale(AimSmoothingState&,const ObjectState&,const config::Storage&,
                          const FinalControlState&,const FinalTargetState&,const std::int64_t& now); //38D10
}
