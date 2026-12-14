#include "final_target.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::uint32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),std::bit_cast<std::int32_t>(a)));}
std::int64_t timestamp(const frame_reads::World& w){return _mm_cvttss_si64(_mm_mul_ss(_mm_set_ss(std::bit_cast<float>(w.fallback_count)),_mm_set_ss(1000.f)));}
float distance(const AimVector& origin,const AimVector& point){
    const auto x=sub(origin[0],point[0]),y=sub(origin[1],point[1]),z=sub(origin[2],point[2]);
    const auto squared=add(add(mul(y,y),mul(x,x)),mul(z,z));
    return _mm_cvtss_f32(_mm_div_ss(_mm_sqrt_ss(_mm_set_ss(squared)),_mm_set_ss(100.f)));
}
void actor_target(FinalTargetContext& c){
    auto& s=c.state;const auto* actor=c.aim.target;
    if(!actor){s.forced_actor=0;update_motion(c.motion,0,0,{});return;}
    s.auxiliary=0;s.forced_actor=c.actors.prefer_downed!=0;
    const auto center=business::field<AimVector>(*actor,0x368);
    update_motion(c.motion,business::field<std::uint64_t>(*actor,8),timestamp(c.world),center);
    s.distance=distance(c.selected.position,center);
    const auto ring=[&]{if(!business::field<std::uint8_t>(*actor,0x69d)||!select_visible_ring(*actor,s.position))return false;s.selected_bone=16;return true;};
    const auto bone=[&]{return business::field<std::uint8_t>(*actor,0x898)&&select_visible_bone(*actor,s.position,s.selected_bone);};
    if(c.controls.preferred_bone_mask==16){if(ring()||bone())return;}
    else if(bone()||ring())return;
    s.position={0,0,0};
}
}
bool select_final_target(FinalTargetContext& c,bool held){
    auto& s=c.state;
    if(c.vehicle.address){
        if(c.actors.prefer_downed&&c.aim.target&&c.selected_valid&&c.vehicle.score>c.actors.score)actor_target(c);
        else{
            s.vehicle_selected=1;s.auxiliary=1;
            update_motion(c.motion,c.vehicle.address,timestamp(c.world),c.vehicle.position);
            s.position=c.vehicle.position;s.selected_bone=16;s.distance=distance(c.selected.position,s.position);
        }
    }else{
        s.vehicle_selected=0;
        if(c.projectile.node&&!(c.aim.target&&c.selected_valid&&c.projectile.score>c.actors.score)){
            s.auxiliary=1;
            const auto* node=c.projectile.node;
            const AimVector point{sub(frame_reads::load<float>(*node,0x28),integer(c.world.index_a)),sub(frame_reads::load<float>(*node,0x2c),integer(c.world.index_b)),frame_reads::load<float>(*node,0x30)};
            s.position=point;s.distance=distance(c.selected.position,point);
            update_motion(c.motion,frame_reads::load<std::uint64_t>(*node,0),timestamp(c.world),point);s.selected_bone=16;
        }else actor_target(c);
    }
    return s.vehicle_selected||s.forced_actor?true:held;
}
}
