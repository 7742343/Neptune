#pragma once
#include "../business_read_cycle/post_primary.hpp"
#include "../business_read_cycle/aim_support.hpp"

namespace neptune::business_owner {
// 6A924 -> 28350(0x2450,7CBC,7DB4) writes 7DB4 to 2A4968.
// This is the recovered source implementation, never an original-code call.
struct ProjectionBinding {
    const frame_results::Outputs& camera;
    const business_read_cycle::ProjectionState& projection;
    const render_metrics::State& metrics;
    static bool bounded(void* user,const float* point,draw::Point& output){
        const auto& self=*static_cast<const ProjectionBinding*>(user);
        return business_read_cycle::project_in_viewport(point,output,self.camera,self.projection,self.metrics);
    }
    static bool unbounded(void* user,const float* point,draw::Point& output){
        const auto& self=*static_cast<const ProjectionBinding*>(user);
        return business_read_cycle::project_unbounded(point,output,self.camera,self.projection,self.metrics);
    }
    static void project(void* user,const float* point,draw::Point& output){
        (void)unbounded(user,point,output);
    }
};
}
