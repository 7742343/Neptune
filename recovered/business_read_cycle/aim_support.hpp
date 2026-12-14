#pragma once
#include "aim_math.hpp"
#include "geometry_occlusion.hpp"
namespace neptune::business_read_cycle {
struct AimProjectionContext {
    const frame_results::Outputs& camera;
    const ProjectionState& projection;
    const ProjectionDerived& derived;
    const render_metrics::State& metrics;
};
struct LaunchCandidateVisitor {void* user;void(*candidate)(void*,float pitch,float time);};
bool launch_candidates(const AimVector&,const AimVector&,float speed,float gravity,
                       float& yaw,const LaunchCandidateVisitor&); //2B6C
float radius_angle(float distance,float radius,const AimProjectionContext&); //4200
bool cone_clear(const AimVector&,const AimVector&,float ratio,
                const std::array<float,4>&,geometry::OcclusionContext&); //38DD8
bool project_in_viewport(const float*,draw::Point&,const AimProjectionContext&); //7CBC
bool project_in_viewport(const float*,draw::Point&,const frame_results::Outputs&,
                         const ProjectionState&,const render_metrics::State&); // same7CBC, no derived owner
// Interleaved original XYZ/time samples, 16-byte stride. No copied sample owner.
void draw_aim_trajectory(const float*,std::int32_t,float start,float end,
                         std::uint32_t color,float thickness,draw::Writer&,
                         const AimProjectionContext&); //39D24
bool project_launch_marker(float pitch,float yaw,draw::Point&,
                           const AimProjectionContext&); //39E38
}
