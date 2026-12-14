#pragma once
#include "../device_movement/device_movement.hpp"
#include "aim_ballistics.hpp"
#include "aim_math.hpp"
namespace neptune::business_read_cycle {
struct AimCircleJitter {std::int64_t ticks;draw::Point current,previous;float angle;std::uint32_t retained;};
struct AimOffsetJitter {std::int64_t ticks;draw::Point current,previous;float angle;std::uint32_t retained;draw::Point amplitude;};
struct AimSpeedJitter {std::int64_t ticks;draw::Point current,previous,angle;};
static_assert(sizeof(AimCircleJitter)==32&&sizeof(AimOffsetJitter)==40&&sizeof(AimSpeedJitter)==32);
struct AimControllerState {
    std::uint64_t last_stamp; //2A7598
    float last_world_time; //2A75A0
    AimVector last_rotation; //2A75A8..B0
    std::array<std::int32_t,2> pending; //2A75B4/B8, shared with actual output stage
    AimCircleJitter circle; //2A78A8..C8
    AimOffsetJitter offset; //2A78C8..F0
    AimSpeedJitter speed; //2A78F0..7910
};
struct AimControllerContext {
    AimControllerState& state;
    ObjectState& object;
    const ObjectViewState& view;
    const object_names::Entry& metadata;
    const MotionHistory& target_motion;
    const MotionHistory& selected_motion;
    AimPredictionState& prediction;
    FinalTargetState& target;
    const FinalControlState& controls;
    const frame_reads::State& frame;
    const frame_results::Outputs& camera;
    const ProjectionState& projection;
    const ProjectionDerived& derived;
    const render_metrics::State& metrics;
    const config::Storage& options;
    const std::uint8_t& path_warning; //PrimaryState287682
    const std::uint32_t& timing_rate; //2E7F70 canonical frame::FpsCounter::fps, consumed as signed bits
    std::uint32_t& random_seed; //canonical5EA9E0
    devices::Runtime& device;
    const devices::Environment& device_environment;
};
//4599C. Non-projection callers supplying jitter options must provide offsets,
// matching the original's unconditional writes on those branches.
void update_aim_controller(AimControllerContext&,AimVector* projected,draw::Point* movement,std::uint8_t projection_only,float scale,draw::Point* offsets);
}
