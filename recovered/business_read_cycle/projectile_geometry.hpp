#pragma once
#include "bone_reads.hpp"
#include "geometry_publication.hpp"
namespace neptune::business_read_cycle {
// 8084 clips against the camera near plane, then rejects wholly offscreen segments.
bool project_segment(const float*,const float*,draw::Point&,draw::Point&,
                     const frame_results::Outputs&,const ProjectionState&,const render_metrics::State&);
void tangent_basis(const float* normal,float* first,float* second); //75168
namespace geometry {
using GeometryTransform=void(*)(void*,std::uint32_t,float,std::uint32_t,void*); //287520
struct HitContext {
    const Publication& publication;
    const std::uint8_t& world_valid;
    ScenePair& scenes;
    Intersect intersect;
    GeometryTransform transform;
};
//294BC, original first-scene priority, actual Embree hit and normal transform.
bool segment_hit(const float*,const float*,float* point,float* normal,float* distance,HitContext&);
}
}
