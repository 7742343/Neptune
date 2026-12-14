#include "recoil_compensation.hpp"
#include "../graphics_math/trig.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float absolute(float x){return f(std::bit_cast<std::uint32_t>(x)&0x7fffffffu);}
float negative(float x){return f(std::bit_cast<std::uint32_t>(x)^0x80000000u);}
float integer(std::int32_t x){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),x));}
float ticks(std::int64_t x){return _mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),x));}
std::int64_t elapsed(std::int64_t now,std::int64_t before){return std::bit_cast<std::int64_t>(std::uint64_t(now)-std::uint64_t(before));}
std::int32_t nearest(float x){return _mm_cvttss_si32(_mm_round_ps(_mm_set_ss(x),8));}
float down(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),9));}
template<class T>T get(const void* bytes,std::size_t off){T v;std::memcpy(&v,static_cast<const std::uint8_t*>(bytes)+off,sizeof(v));return v;}
}
void update_recoil_compensation(DirectLaunchContext& common,RecoilCompensationState& s,const std::array<float,2>& scalars){
    auto& controller=common.activation.controller;const auto& object=controller.object;
    if(controller.camera.detail_enabled||!object.previous_config[0]||object.previous_config[2])return;
    const auto current_byte=[&](unsigned r){return object.current_results[r-0x2a66c1];};const auto word=[&](unsigned r){return get<std::int16_t>(controller.options.values.data(),r-0x2a60e0);};
    const bool used=common.local.controller_used!=0,first=current_byte(0x2a6761)!=0,second=current_byte(0x2a6762)!=0;auto first_scale=word(0x2a618c);const auto second_scale=word(0x2a6190);
    if(!((first_scale||used)&&first)&&!((second_scale||used)&&second))return;
    if(used)first_scale=word(0x2a618e);
    const auto scale=div(integer(first?first_scale:second_scale),100.f);const auto recoil=get<AimVector>(object.current_results.data(),0x2a66f0-0x2a66c1);const auto units=controller.derived.movement;
    std::int32_t dx=0,dy=0;
    if(recoil[2]==0.f&&recoil[1]==0.f){s.previous[1]=10000.f;s.previous[2]=10000.f;s.vertical_remainder=0;}
    else{
        auto y=s.previous[1]==10000.f?0.f:s.previous[1],z=s.previous[2]==10000.f?0.f:s.previous[2];if(recoil[1]>y)y=recoil[1];if(recoil[2]>z)z=recoil[2];
        s.previous[1]=recoil[1];s.previous[2]=recoil[2];const auto value=add(mul(sub(sub(y,recoil[1]),sub(z,recoil[2])),div(mul(negative(scalars[1]),scale),units[1])),s.vertical_remainder);
        dy=nearest(value);s.vertical_remainder=sub(value,integer(dy));
    }
    if(recoil[0]==0.f){s.horizontal_remainder=0;s.previous[0]=10000.f;}
    else{
        auto x=s.previous[0]==10000.f?0.f:s.previous[0];if(absolute(recoil[0])>absolute(x))x=recoil[0];s.previous[0]=recoil[0];
        const auto value=add(mul(div(mul(scale,scalars[0]),units[0]),sub(x,recoil[0])),s.horizontal_remainder);dx=nearest(value);s.horizontal_remainder=sub(value,integer(dx));
    }
    if(!dx&&!dy)return;
    auto& pending=controller.state.pending;auto out_x=pending[0],out_y=pending[1];
    if(word(0x2a6182)!=0&&!used&&first){
        const auto now=controller.frame.time.milliseconds;
        if(elapsed(now,s.jitter_stamp)>300){
            s.jitter_stamp=now;s.jitter_previous=s.jitter_current;const auto random=random_between(controller.random_seed,1,3);
            s.jitter_angle=normalize_aim_angle(add(add(s.jitter_angle,f(0x40490fdb)),mul(ticks(random),f(0x3ec90fdb))));
            const AimProjectionContext projection{controller.camera,controller.projection,controller.derived,controller.metrics};const auto radius=radius_angle(10000.f,integer(word(0x2a6182)),projection);
            s.jitter_current={div(mul(graphics_math::sine(s.jitter_angle),radius),units[0]),div(mul(graphics_math::cosine(s.jitter_angle),radius),units[1])};
        }
        const auto time=ticks(elapsed(now,s.jitter_stamp));const draw::Point interpolated{add(div(mul(sub(s.jitter_current.x,s.jitter_previous.x),time),300.f),s.jitter_previous.x),add(div(mul(sub(s.jitter_current.y,s.jitter_previous.y),time),300.f),s.jitter_previous.y)};
        out_x=_mm_cvttss_si32(_mm_set_ss(add(down(sub(interpolated.x,s.jitter_applied.x)),integer(pending[0]))));out_y=_mm_cvttss_si32(_mm_set_ss(add(down(sub(interpolated.y,s.jitter_applied.y)),integer(pending[1]))));
        s.jitter_applied={down(interpolated.x),down(interpolated.y)};
    }
    pending[0]=std::bit_cast<std::int32_t>(std::uint32_t(out_x)-std::uint32_t(dx));pending[1]=std::bit_cast<std::int32_t>(std::uint32_t(out_y)+std::uint32_t(dy));
}
}
