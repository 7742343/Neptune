#include "projectile_selection.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float x){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(x)));}
float integer(std::uint32_t x){return _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(x))));}
}
ProjectileCandidate select_projectile(ProjectileSelectionContext& context){
    ProjectileCandidate result{nullptr,std::bit_cast<float>(0x7f7fffffu)};auto& c=context.common;
    if(c.frame.entity.immediate||!c.options.values[0x2a60f8-0x2a60e0]||!c.frame.controls.ready_a||!context.object.previous_config[0])return result;
    for(std::int32_t i=0;i<c.frame.primary_count;++i){
        auto& node=*c.frame.primary[i];
        if(frame_reads::load<std::uint8_t>(node,0x14)!=37||!frame_reads::load<std::uint8_t>(node,0x1b)||!frame_reads::load<std::uint8_t>(node,0x19))continue;
        const auto source=frame_reads::load<std::array<float,3>>(node,0x28);
        const std::array<float,3> point{sub(source[0],integer(c.frame.world.index_a)),sub(source[1],integer(c.frame.world.index_b)),source[2]};
        if(!project_point(point.data(),c.bones.projected,c.camera,c.projection,c.metrics))continue;
        const auto dx=sub(c.selected.position[0],point[0]),dy=sub(c.selected.position[1],point[1]),dz=sub(c.selected.position[2],point[2]);
        c.state.distance=_mm_cvttss_si32(_mm_set_ss(div(root(add(add(mul(dx,dx),mul(dy,dy)),mul(dz,dz))),100.f)));
        if(c.state.distance>80)continue;
        if(geometry::occlusion_mask(context.view.origin.data(),point.data(),1,context.geometry))continue;
        const auto x=sub(context.screen_center_x,c.bones.projected.x),y=sub(context.screen_center_y,c.bones.projected.y);
        const auto distance=root(add(mul(y,y),mul(x,x)));
        const auto size=_mm_cvtss_f32(_mm_max_ss(_mm_set_ss(point_screen_size(point.data(),100.f,c.camera,c.projection)),_mm_set_ss(8.f)));
        const auto score=mul(add(div(12.f,size),1.f),distance);
        if(result.score>score&&c.display.radius>distance){result.score=score;result.node=&node;}
    }
    return result;
}
}
