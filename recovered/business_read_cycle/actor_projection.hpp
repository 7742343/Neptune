#pragma once
#include "projection_update.hpp"
namespace neptune::business_read_cycle {
struct ActorProjectionState {std::uint64_t offscreen,behind;}; //2A6778/80
struct ActorProjectionContext {
    const ActorState& actor;
    const frame_results::Outputs& camera;
    const ProjectionState& projection;
    const ProjectionDerived& derived;
    const render_metrics::State& metrics;
    BoneState& bones;
    ActorProjectionState& state;
};
bool project_point_depth(const float*,draw::Point&,float& depth,const frame_results::Outputs&,
                         const ProjectionState&,const render_metrics::State&); //7F7C
float point_screen_size(const float*,float,const frame_results::Outputs&,const ProjectionState&); //42B8
void actor_project(Actor&,ActorProjectionContext&); //32DD0 ->33C58, complete
}
