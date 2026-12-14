#pragma once
#include "bone_reads.hpp"
#include "../render_options/render_options.hpp"
#include "../remaining_task_stages/remaining_task_stages.hpp"
namespace neptune::business_read_cycle {
struct ProjectionDerived {
    float previous_fov; //2876CC
    std::array<std::array<float,3>,3> basis; //287740/750/760; gaps are not owned
    std::array<float,2> movement; //2876A8/AC
};
void euler_matrix(const float* rotation,float* matrix); //7B20
void update_projection(ProjectionState&,ProjectionDerived&,frame_reads::State&,
                       const frame_results::Outputs&,const render_metrics::State&,
                       const render_options::State&); //319C
void update_movement(ProjectionDerived&,const frame_reads::State&,
                     const frame_results::Outputs&,
                     const remaining_task_stages::PrimaryState&); //3E78
}
