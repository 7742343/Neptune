#pragma once
#include "launch_display.hpp"
namespace neptune::business_read_cycle {
struct LaunchSearchState {
    float retained_pitch,retained_yaw;AimVector retained_point; //2C7708/0C/10
    Actor* candidate;float distance_limit;std::uint32_t preferred_identity; //2C7720/28/2C
    float best_metric,lowest_pitch,highest_pitch; //20AD98/9C/A0
    std::uint32_t solution_identity;float solution_pitch,solution_yaw; //2C7760/64/68
    AimVector solution_point;draw::Point projected;std::uint8_t projected_valid; //2C776C/78/80
};
//61C23..6296B: original actor choice, ordered ballistic search,500ms
//retention and controller publication. allow_selected is ActorState::force.
void search_trajectory_launch(LaunchPreviewContext&,LaunchSearchRetention&,
                              LaunchSearchState&,const std::uint8_t& allow_selected);
}
