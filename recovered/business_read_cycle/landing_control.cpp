#include "landing_control.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float absolute(float x){return f(std::bit_cast<std::uint32_t>(x)&0x7fffffffu);}
float negative(float x){return f(std::bit_cast<std::uint32_t>(x)^0x80000000u);}
float integer(std::int32_t x){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),x));}
float ticks(std::int64_t x){return _mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),x));}
float unsigned_ticks(std::uint64_t x){if(x<=0x7fffffffffffffffull)return ticks(static_cast<std::int64_t>(x));const auto half=ticks(static_cast<std::int64_t>((x>>1)|(x&1)));return add(half,half);}
bool gt(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b));}
bool ge(float a,float b){return _mm_comige_ss(_mm_set_ss(a),_mm_set_ss(b));}
std::int16_t option(const config::Storage& o,unsigned r){std::int16_t out;std::memcpy(&out,o.values.data()+r-0x2a60e0,2);return out;}
std::int32_t product(const AimControllerContext& c){return std::bit_cast<std::int32_t>(std::uint32_t(std::int32_t(option(c.options,0x2a60fa)))*c.timing_rate);}
float selected_angle(const frame_reads::Selection& s,unsigned offset){float out;std::memcpy(&out,reinterpret_cast<const std::uint8_t*>(&s.result)+offset,4);return out;}
}
std::uint8_t control_landing(const LandingSolution& solution,std::int8_t kind,
    const RetainedTargetDecision& held,std::uint8_t controller_used,LandingControlContext& c){
    auto& a=c.common;auto& controller=a.state;auto& state=c.state;auto& selection=c.selection;
    const auto finish=[&](){if(!controller_used)controller.last_world_time=f(a.frame.world.fallback_count);return controller_used;};
    if(solution.pitch==0.f)return finish();
    if(a.options.values[0x2a6192-0x2a60e0]||ui::interaction::combined_key(c.keys,option(a.options,0x2a6194))){
        const auto difference=sub(selected_angle(selection,0),solution.pitch);
        auto direction=gt(difference,f(0x3e808312))?1:0;
        if(gt(f(0xbe808312),difference))direction=-1;
        if(direction){
            const auto speed=div(integer(option(a.options,0x2a6196)),100.f);
            const auto elapsed=unsigned_ticks(a.camera.stamp-state.last_stamp);
            const auto interval=div(div(integer(product(a)),144.f),speed);
            if(ge(elapsed,interval)){
                const auto milliseconds=_mm_cvttss_si64(_mm_set_ss(div(20.f,speed)));
                const auto delta=std::bit_cast<std::int64_t>(std::uint64_t(a.frame.time.milliseconds)-std::uint64_t(state.last_milliseconds));
                if(delta>=milliseconds&&devices::check(a.device,a.device_environment,0)==1){
                    const auto pitch=selected_angle(selection,0),error=absolute(sub(pitch,solution.pitch));
                    std::uint8_t count=0;
                    if(gt(error,state.last_error)||pitch==85.f||pitch==45.f)count=static_cast<std::uint8_t>(state.stalled+1);
                    state.last_error=error;state.stalled=count;
                    if(count>10)state.inverted=!state.inverted;
                    devices::operation_e0(a.device,a.device_environment,static_cast<std::uint16_t>(state.inverted?direction:-direction));
                    state.last_stamp=a.camera.stamp;state.last_milliseconds=a.frame.time.milliseconds;
                }
            }
            selection.ready=0;
        }else selection.ready=1;
    }
    auto yaw=sub(solution.yaw,selected_angle(selection,4));const auto units=a.derived.movement[0];
    if(gt(yaw,180.f))yaw=add(yaw,-360.f);else if(gt(-180.f,yaw))yaw=add(yaw,360.f);
    selection.phase=gt(2.f,absolute(div(yaw,units)));
    if(selection.phase)return finish();
    const auto enabled=(kind==0||kind==2)?held.primary:kind==1?held.vehicle:kind==3?held.marker:0;
    if(!enabled)return finish();
    const auto limit=mul(minimum(sub(f(a.frame.world.fallback_count),controller.last_world_time),f(0x3c888889)),40.f);
    const auto bounded=gt(negative(limit),yaw)?negative(limit):minimum(limit,yaw);
    const auto step=_mm_cvttss_si32(_mm_round_ps(_mm_set_ss(div(bounded,units)),8));
    if(!step)return 1;
    const auto elapsed=unsigned_ticks(a.camera.stamp-controller.last_stamp);
    const auto interval=div(integer(product(a)),144.f);
    if(!ge(elapsed,interval))return 1;
    AimVector rotation;std::memcpy(rotation.data(),a.camera.rotation.data(),12);
    const auto rotation_change=add(absolute(sub(rotation[0],controller.last_rotation[0])),absolute(sub(rotation[1],controller.last_rotation[1])));
    if(!ge(rotation_change,mul(units,f(0x3efae148)))){
        if(!ge(unsigned_ticks(a.camera.stamp-controller.last_stamp),add(interval,interval)))return 1;
    }
    controller.pending[0]=std::bit_cast<std::int32_t>(std::uint32_t(controller.pending[0])+std::uint32_t(step));
    controller.last_world_time=f(a.frame.world.fallback_count);controller.last_rotation=rotation;controller.last_stamp=a.camera.stamp;
    return 1;
}
}
