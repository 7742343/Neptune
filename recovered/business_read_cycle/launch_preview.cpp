#include "launch_preview.hpp"
#include "post_primary.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float bits(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
bool above(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b))!=0;}
bool above_equal(float a,float b){return _mm_comige_ss(_mm_set_ss(a),_mm_set_ss(b))!=0;}
void prefix(void* out,const trajectory::Parameters& p){
    //53E5C copies exactly0x48 bytes;the request's final20 bytes are filled later.
    std::memcpy(out,&p,0x1c);std::memcpy(static_cast<std::uint8_t*>(out)+0x1c,reinterpret_cast<const std::uint8_t*>(&p)+0x4e0,0x2c);
}
template<class T>void put(trajectory::Request& r,std::size_t off,const T& v){std::memcpy(r.bytes.data()+off,&v,sizeof(v));}
void clear_flags(LaunchOriginState& o){o.local_locked=0;o.frozen=0;o.queued=0;o.predicted_valid=0;o.predicted_selected=0;}
}
void update_launch_preview(LaunchPreviewContext& c){
    auto& prep=c.preparation;auto& common=prep.common;auto& activation=common.activation;auto& control=activation.controller;
    auto& p=prep.local.parameters;auto& origin=prep.origin;auto& preview=c.preview;auto& life=c.lifecycle;
    const auto& object=control.object;const auto mode=object.current_results[0x2a66d0-0x2a66c1];const auto category=object.previous_config[3];
    AimVector rotation;std::memcpy(rotation.data(),control.camera.rotation.data(),12);
    const auto now=bits(control.frame.world.fallback_count);const auto elapsed=[&](){float x;std::memcpy(&x,object.current_results.data()+0x2a66d4-0x2a66c1,4);return x;};
    preview.found=0;preview.time=0;preview.sample_count=0;preview.hit_count=0;
    if(prep.local.valid&&prep.local.enabled&&!origin.frozen){
        const auto pitch=mul(add(rotation[0],15.f),bits(0x3c8efa35)),yaw=mul(rotation[1],bits(0x3c8efa35));
        AimVector endpoint{};float time=0;std::int32_t count=0,hits=0;
        const trajectory::SimulationOutput output{&endpoint,preview.samples.data(),&count,&time,preview.hit_points.data(),preview.hit_normals.data(),&hits,preview.hit_times.data(),preview.tangent_first.data(),preview.tangent_second.data()};
        trajectory::simulate(p,p.targets[0],pitch,yaw,output,1,1,c.hits,activation.geometry);
        preview.sample_count=count;preview.hit_count=hits;preview.pitch=pitch;preview.yaw=yaw;
        trajectory::Selection chosen{-1,{0,0,0},0};trajectory::select(p,preview.samples.data(),count,chosen,activation.geometry);
        if(chosen.index<0){preview.selected_index=-1;preview.endpoint=endpoint;preview.time=time;}
        else{preview.found=1;preview.selected_index=chosen.index;preview.endpoint=chosen.point;preview.time=chosen.time;}
        if(preview.sample_count>1&&!origin.frozen){origin.predicted_time=preview.time;origin.predicted_valid=1;origin.predicted_selected=static_cast<std::uint8_t>(preview.found);}
    }
    std::uint8_t current=5;
    if(!prep.local.enabled){clear_flags(origin);life.has_slots=0;}
    else{
        if(category==10)current=mode;
        const auto* actor=control.frame.selection.actor;
        if(current==3&&life.last_mode!=3&&actor){
            common.local.origin=activation.bones.selected_vector;
            const auto& value=common.local.origin;
            origin.local_position=(value[0]==0.f&&value[1]==0.f&&value[2]==0.f)?business::field<AimVector>(*actor,0x2f0):value;
            origin.held_since=now;origin.local_locked=1;origin.frozen=0;origin.queued=0;
            if(prep.local.valid)prefix(origin.cached.data(),p);
        }
        bool freeze=false;
        if(current==3){if(origin.local_locked&&!origin.queued)freeze=above_equal(sub(now,origin.held_since),bits(0x3ecccccd));}
        else freeze=origin.local_locked&&!origin.queued;
        if(freeze&&actor){
            origin.matrix=business::field<std::array<float,16>>(*actor,0x1f8);matrix_point(origin.frozen_position.data(),origin.local_position.data(),origin.matrix.data());
            origin.pitch=add(mul(rotation[0],bits(0x3c8efa35)),bits(0x3e860a92));origin.yaw=mul(rotation[1],bits(0x3c8efa35));origin.frozen=1;
            trajectory::Request request;if(prep.local.valid)prefix(request.bytes.data(),p);else std::memcpy(request.bytes.data(),origin.cached.data(),origin.cached.size());
            put(request,4,origin.frozen_position);put(request,0x48,origin.pitch);put(request,0x4c,origin.yaw);
            put(request,0x50,add(origin.held_since,bits(0x3ee66667)));put(request,0x54,maximum(bits(0x3d4ccccd),sub(sub(prep.state.duration,elapsed()),bits(0x3ee66667))));
            put(request,0x58,preview.found&&above(preview.time,0.f)?preview.time:0.f);trajectory::enqueue(c.slots,request);origin.queued=1;
        }
        if(current!=3&&(origin.local_locked||origin.frozen||origin.queued))clear_flags(origin);
        life.has_slots=trajectory::any(c.slots);
        if(life.last_mode!=current&&current<=1)common.state.expired=0;
    }
    life.last_mode=current;
    if(prep.local.valid&&!common.state.expired&&prep.local.enabled&&category==10){
        if(mode==2&&origin.predicted_valid&&above(origin.predicted_time,0.f)){
            life.release_time=add(origin.predicted_selected?origin.predicted_time:bits(0x3f0ccccc),bits(0x3ee66667));
            if(prep.local.automatic_release&&above_equal(sub(life.release_time,bits(0x3d23d70a)),sub(prep.state.duration,elapsed()))){
                if(!activation.flags.fire_latched){activation.flags.fire_latched=1;activation.flags.fire_suppressed=1;}common.state.expired=1;
            }
        }else life.release_time=-1.f;
    }else if(mode!=2)life.release_time=-1.f;
}
}
