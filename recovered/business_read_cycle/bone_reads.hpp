#pragma once
#include "actor_consume.hpp"
#include "object_reads.hpp"
#include "../draw_commands/formatted_text.hpp"
#include "../render_metrics/render_metrics.hpp"
namespace neptune::business_read_cycle {
struct ProjectionState {
    float x_scale,y_scale; //2876EC/FC
    std::array<float,16> matrix; //287700
};
struct BoneState {
    std::array<std::uint32_t,64> observed; //2A7990
    std::int32_t observed_count; //2A7A90
    draw::Point projected; //2A7628
    std::array<float,3> selected_vector; //2D23C8
};
struct BoneContext {
    frame_reads::State& frame;
    const ObjectState& object;
    const ConsumeState& consume;
    BoneState& state;
    const ProjectionState& projection;
    const frame_results::Outputs& camera;
    const render_metrics::State& metrics;
    object_catalog::Pool& names;
    const object_catalog::Remote& remote;
    const object_catalog::Memory& memory;
    // Separate actual VMMDLL_MemRead boundary; read_name uses MemReadEx.
    std::int32_t(*plain_read)(memory::Handle,std::uint32_t,std::uint64_t,void*,std::uint32_t);
    const Log& log;
    draw::Writer& writer;
    const frame_reads::Reader& reader;
};
void transform_matrix(const float* transform,float* matrix); //3D2C
void matrix_point(float* out,const float* in,const float* matrix); //29A4
bool project_point(const float*,draw::Point&,const frame_results::Outputs&,const ProjectionState&,const render_metrics::State&); //7E84
std::int32_t bone_count(std::uint64_t,BoneContext&); //46B68 including name-reader side effects
void actor_prepare_second(Actor&,BoneContext&); //3362C ->39F10
}
