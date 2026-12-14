#pragma once
#include "projection_update.hpp"
namespace neptune::business_read_cycle {
using BodyVector=std::array<float,3>;
// Original 0x184 local polygon record. The two flags belong to its producer.
struct BodyPolygon {
    std::array<draw::Point,24> first,second;
    std::uint8_t first_count,second_count,first_flag,second_flag;
};
static_assert(sizeof(BodyPolygon)==0x184&&offsetof(BodyPolygon,first_count)==0x180);
void draw_body_polygon(draw::Writer&,const draw::Point*,std::int32_t,std::uint32_t fill,std::uint32_t outline); //377D8
void draw_body_polygons(draw::Writer&,const BodyPolygon&,std::uint32_t fill,std::uint32_t outline,std::uint32_t second_fill); //39C8C
void draw_body_capsule(draw::Writer&,draw::Point,draw::Point,float,std::uint32_t); //3BC38
BodyVector actor_shoulder_direction(const Actor&,const BodyVector& fallback); //44BB8
BodyVector actor_hip_direction(const Actor&,const BodyVector& fallback); //43638
BodyVector normalize_body_axis(const BodyVector&,const BodyVector&); //434CC
BodyVector body_ellipse_offset(const BodyVector& axis,const BodyVector& normal,float major,float minor,const BodyVector& view_right); //3E4B4
struct ActorBodyProjectionContext {
    const frame_results::Outputs& camera;
    const ProjectionState& projection;
    const render_metrics::State& metrics;
    const BodyVector& view_right; //canonical ProjectionDerived.basis[0]
};
bool project_actor_torso(const Actor&,std::array<draw::Point,6>&,const BodyVector& translation,const ActorBodyProjectionContext&); //3E704
}
