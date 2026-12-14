#pragma once
#include "projection_update.hpp"
#include "geometry_occlusion.hpp"
namespace neptune::business_read_cycle {
// Every member aliases its canonical owner; this stage creates no global state.
struct ActorVisibilityContext {
    const ProjectionState& projection;
    const ProjectionDerived& derived;
    const frame_results::Outputs& camera;
    const render_metrics::State& metrics;
    const std::array<float,3>& origin; //ObjectViewState.origin,287770
    geometry::OcclusionContext& geometry;
};
float visibility_arccosine(float); //F5400 -> F9010, consumed scalar lane
void project_actor_joints(Actor&,ActorVisibilityContext&); //42244
void sample_actor_ring(Actor&,ActorVisibilityContext&); //436D4
void actor_visibility_boundary(float*,const float*,const float*,std::uint8_t,float,ActorVisibilityContext&); //4489C
void update_actor_visibility(Actor&,ActorVisibilityContext&); //43938
}
