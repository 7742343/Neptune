#include "aim_trigger.hpp"
#include "../remaining_task_stages/rotation_math.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float absolute(float a){return f(std::bit_cast<std::uint32_t>(a)&0x7fffffffu);}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
std::int64_t elapsed(std::int64_t a,std::int64_t b){return std::bit_cast<std::int64_t>(std::uint64_t(a)-std::uint64_t(b));}
template<class T>T get(const void* p,std::size_t off){T out;std::memcpy(&out,static_cast<const std::uint8_t*>(p)+off,sizeof(out));return out;}
template<class T>T current(const ObjectState& o,unsigned r){return get<T>(o.current_results.data(),r-0x2a66c1);}
template<class T>T previous(const ObjectState& o,unsigned r){return get<T>(o.previous_config.data(),r-0x2a6559);}
std::int16_t option(const config::Storage& o,unsigned r){return get<std::int16_t>(o.values.data(),r-0x2a60e0);}
}
void update_aim_trigger(AimTriggerContext& c){
    auto& state=c.state;auto& a=c.activation;auto& controller=a.controller;auto& object=controller.object;auto& target=controller.target;
    const auto& options=controller.options;const auto& now=controller.frame.time.milliseconds;const auto special=previous<std::uint8_t>(object,0x2a655a);
    const auto history_mode=previous<std::uint8_t>(object,0x2a655b);
    const auto clear_history=[&]{if(history_mode){state.count=0;state.next=0;}};
    const auto positioned=[&]{return get<std::uint64_t>(target.position.data(),0)!=0||std::bit_cast<std::uint32_t>(target.position[2])!=0;};
    const auto allowed=[&]{const auto amount=current<float>(object,0x2a66dc);return amount>.7f||((current<float>(object,0x2a66e4)>0.f||amount==0.f)&&controller.controls.distance_limit>=target.distance);};
    if(!c.gate.trigger_controls||option(options,0x2a61a6)==0||controller.camera.detail_enabled||a.menu_visible||!previous<std::uint8_t>(object,0x2a6559)||!a.aim.target||!positioned()||!allowed()||a.flags.fire_latched){clear_history();return;}
    const auto age=elapsed(now,state.last_fire_ticks);if(age<80){clear_history();return;}
    if(current<std::int32_t>(object,0x2a66ec)>=state.last_ammunition&&age<200){clear_history();return;}
    const auto origin=current<AimVector>(object,0x2a673c);
    if(!a.local.controller_used){AimBallisticContext ballistic{object,controller.view,controller.metadata,controller.target_motion,controller.prediction};predict_ballistic_target(target.position,origin,ballistic);}
    const auto x=sub(target.position[0],a.state.original_position[0]),y=sub(target.position[1],a.state.original_position[1]);
    const auto z=sub(sub(target.position[2],controller.prediction.vertical_compensation),a.state.original_position[2]);
    const auto vertical=sub(target.position[2],a.state.original_position[2]);
    const auto size=business::field<float>(*a.aim.target,0x250);a.local.projected={x,y,z};
    build_actor_body_polygons(*a.aim.target,size,origin,state.polygons,a.local.projected,c.visibility);
    const auto camera_rotation=get<AimVector>(controller.camera.rotation.data(),0);auto rotation=camera_rotation;
    AimVector observer;
    if(current<float>(object,0x2a66dc)>.7f){
        const auto q=current<std::array<float,4>>(object,0x2a66fc);
        const auto norm=root(add(add(add(mul(q[1],q[1]),mul(q[0],q[0])),mul(q[2],q[2])),mul(q[3],q[3])));
        if(f(0x38d1b717)>absolute(sub(norm,1.f)))remaining_task_stages::rotation_math::quaternion_to_euler(q.data(),rotation.data());
        else if(current<std::uint8_t>(object,0x2a66c1)){rotation[0]=current<float>(object,0x2a66c4);rotation[1]=current<float>(object,0x2a66c8);}
        rotation[2]=camera_rotation[2];observer=origin;
    }else observer=get<AimVector>(controller.camera.position.data(),0);
    std::array<float,16> matrix;euler_matrix(rotation.data(),matrix.data());const AimVector translation{x,y,vertical};
    const bool matched=score_aim_body(observer,matrix,2.5f,*a.aim.target,state.polygons,translation,.8f,nullptr,1);
    const auto fire=[&]{state.last_ammunition=current<std::int32_t>(object,0x2a66ec);state.last_fire_ticks=now;a.flags.fire_active=1;a.flags.fire_latched=1;};
    if(special){
        const volatile float ratio_eager=minimum(div(mul(controller.metrics.half_height,3.f),size),25.f);const auto ratio=ratio_eager;
        if(matched&&cone_clear(origin,target.position,ratio,current<std::array<float,4>>(object,0x2a66fc),a.geometry)){
            const auto adjustment=mul(div(integer(option(options,0x2a61ac)),100.f),ratio);
            if(score_aim_body(observer,matrix,adjustment,*a.aim.target,state.polygons,translation,.8f,nullptr,1))fire();
        }
        return;
    }
    if(history_mode){
        auto& sample=state.history[static_cast<std::size_t>(state.next)];sample.ticks=now;sample.accepted=static_cast<std::uint8_t>(matched);
        state.next=std::bit_cast<std::int32_t>((std::uint32_t(state.next)+1)&63u);
        if(state.count<64)state.count=std::bit_cast<std::int32_t>(std::uint32_t(state.count)+1);
        if(!matched)return;
        const auto required=div(integer(option(options,0x2a61b0)),100.f);const auto horizon=option(options,0x2a61ae);
        std::int32_t considered=0,accepted=0;
        for(std::int32_t i=0;i<state.count;++i){const auto index=(std::uint32_t(state.next)-std::uint32_t(i)-1)&63u;const auto& entry=state.history[index];if(elapsed(now,entry.ticks)>horizon)break;++considered;if(entry.accepted)++accepted;}
        const auto ratio=considered>0?div(integer(accepted),integer(considered)):0.f;
        if(!(ratio>=required))return;
    }else if(!matched)return;
    fire();
}
}
