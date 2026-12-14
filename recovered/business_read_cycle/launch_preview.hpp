#pragma once
#include "launch_preparation.hpp"
namespace neptune::business_read_cycle {
struct LaunchPreviewState {
    std::uint32_t found;std::int32_t selected_index; //2C5D30/34
    float pitch,yaw,time;AimVector endpoint; //2C5D38..4F
    std::array<trajectory::Sample,384> samples;std::int32_t sample_count; //2C5D50/2C7550
    std::array<AimVector,8> hit_points,hit_normals; //2C7554/2C75B4
    std::array<float,8> hit_times; //2C7614
    std::array<AimVector,8> tangent_first,tangent_second; //2C7634/2C7694
    std::int32_t hit_count; //2C76F4
};
static_assert(sizeof(LaunchPreviewState)==0x19c8);
struct LaunchLifecycleState {
    std::uint8_t last_mode; //20AD90
    std::uint8_t has_slots; //2D23C0
    float release_time; //20AE38
};
struct LaunchPreviewContext {
    LaunchPreparationContext& preparation;
    LaunchPreviewState& preview;
    LaunchLifecycleState& lifecycle;
    trajectory::Slots& slots;
    geometry::HitContext& hits;
};
//609BC..610D0: actual simulation/selection,origin capture,queued launch and release.
void update_launch_preview(LaunchPreviewContext&);
}
