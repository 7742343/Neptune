#pragma once
#include "geometry_occlusion.hpp"
#include "projectile_geometry.hpp"
#include <cstddef>

namespace neptune::business_read_cycle::trajectory {
using Vector=std::array<float,3>;
struct Target {
    Vector first,second,third,direction;
    std::array<Vector,8> body;
    std::int32_t body_count;
    std::uint32_t padding;
};
static_assert(sizeof(Target)==0x98);
struct Parameters {
    std::int32_t mode;
    Vector origin,velocity;
    std::array<Target,8> targets;
    std::int32_t target_count;
    float speed,gravity,duration;
    float sphere_radius,cone_range,cone_cosine,cylinder_radius,end_radius;
    float elasticity,friction,padding_radius;
};
static_assert(offsetof(Parameters,target_count)==0x4dc);
static_assert(offsetof(Parameters,padding_radius)==0x508);
static_assert(sizeof(Parameters)==0x50c);
struct Sample {Vector point;float time;};
struct Selection {std::int32_t index;Vector point;float time;};
static_assert(sizeof(Sample)==16&&sizeof(Selection)==20);
float segment_distance_squared(const Vector&,const Vector&,const Vector&); //4545C
bool intersects_body(const Target&,const Vector&,float padding); //44C5C
bool accepts(const Parameters&,const Target&,const Vector&,std::uint8_t skip_occlusion,
             float* distance,geometry::OcclusionContext&); //75684
// Original fixed target set contains at most eight records, matching Parameters.
void select(const Parameters&,const Sample*,std::int32_t,Selection&,
            geometry::OcclusionContext&); //75A10
struct SimulationOutput {
    Vector* endpoint;
    Sample* samples; //384 entries when non-null
    std::int32_t* sample_count;
    float* time;
    Vector* hit_points; //8 entries; both point/normal arrays must be present
    Vector* hit_normals;
    std::int32_t* hit_count;
    float* hit_times;
    Vector* tangent_first;
    Vector* tangent_second;
};
static_assert(sizeof(SimulationOutput)==0x50);
//75DC8's value-carrying output block and complete75E4C simulation. Geometry
//uses the same real scenes/publication as the frame; no original-image calls.
bool simulate(const Parameters&,const Target&,float pitch,float yaw,const SimulationOutput&,
              std::uint8_t skip_occlusion,std::uint8_t trajectory_only,
              geometry::HitContext&,geometry::OcclusionContext&);
//76AAC has its own initial/end acceptance and early-exit policy. It is not
//equivalent to calling simulate() with null output pointers.
bool reaches(const Parameters&,const Target&,float pitch,float yaw,std::uint8_t skip_occlusion,
             geometry::HitContext&,geometry::OcclusionContext&);
}
