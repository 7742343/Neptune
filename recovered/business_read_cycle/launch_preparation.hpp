#pragma once
#include "direct_launch.hpp"
#include "trajectory.hpp"
#include "trajectory_slots.hpp"
namespace neptune::business_read_cycle {
struct LaunchOriginState {
    float predicted_time; //2C5C40
    std::uint8_t predicted_valid,predicted_selected,local_locked; //2C5C44/45/46
    AimVector local_position;float held_since; //2C5C48/54
    std::uint8_t frozen,queued; //2C5C58/59
    AimVector frozen_position; //2C5C60
    std::array<float,16> matrix; //2C5C70
    float pitch,yaw; //2C5CB0/B4
    std::array<std::uint8_t,0x48> cached; //2C5CC0..2C5D08; request prefix only
};
struct LaunchPreparationState {
    AimVector velocity,last_position; //2C5D08/18
    float last_time;std::uint8_t velocity_valid; //2C5D24/28
    float duration; //20AD94
};
struct LaunchPreparedFrame {
    trajectory::Parameters parameters; //RBP+EF0
    std::uint8_t enabled,automatic_release,valid; //RBP+66A8,R12B,RBP+6698
    std::uint16_t path_color,target_color,hit_color; //options2A616C/6E/72
    float hit_radius;std::uint8_t hit_style; //options2A6170/74
};
struct LaunchPreparationContext {
    LaunchOriginState& origin;
    LaunchPreparationState& state;
    LaunchPreparedFrame& local;
    DirectLaunchContext& common;
    business::ActorTable& actors;
};
//5F38F..5F53B and60342..609BC, including60B8B empty-target edge.
//The first sixteen eligible actors are partially sorted to select at most eight.
void prepare_trajectory_launch(LaunchPreparationContext&);
}
