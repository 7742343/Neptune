#include "aim_ballistics.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t bits){return std::bit_cast<float>(bits);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
template<class T>T previous(const ObjectState& s,std::uint32_t at){T value;std::memcpy(&value,s.previous_config.data()+at-0x2a6559,sizeof(value));return value;}
template<class T>T current(const ObjectState& s,std::uint32_t at){T value;std::memcpy(&value,s.current_results.data()+at-0x2a66c1,sizeof(value));return value;}
float length(const AimVector& a,const AimVector& b){const auto x=sub(a[0],b[0]),y=sub(a[1],b[1]),z=sub(a[2],b[2]);return root(add(add(mul(y,y),mul(x,x)),mul(z,z)));}
}
float ballistic_speed(const ObjectState& object,float value){
    if(!previous<std::uint8_t>(object,0x2a6616)){
        const auto speed=previous<float>(object,0x2a65ac);return speed<2.f?700.f:speed;
    }
    const auto count=previous<std::int32_t>(object,0x2a6618);
    if(count!=1&&!(previous<float>(object,0x2a661c)>value)){
        if(value>=previous<float>(object,0x2a6614+count*8))return previous<float>(object,0x2a6618+count*8);
        for(std::int32_t i=0;i<count-1;++i){
            const auto left=previous<float>(object,0x2a661c+i*8),right=previous<float>(object,0x2a6624+i*8);
            if(value>=left&&right>value){const auto a=previous<float>(object,0x2a6620+i*8),b=previous<float>(object,0x2a6628+i*8);return add(mul(div(sub(value,left),sub(right,left)),sub(b,a)),a);}
        }
    }
    return previous<float>(object,0x2a6620);
}
float ballistic_drop(const ObjectState& object,const AimVector& point,const AimVector& origin,float* time){
    const auto x=sub(origin[0],point[0]),y=sub(origin[1],point[1]),z=sub(origin[2],point[2]);
    const auto h2=add(mul(y,y),mul(x,x)),horizontal=root(h2),vertical=sub(point[2],origin[2]),size=root(add(mul(z,z),h2));
    // Original executes the vertical division even for a zero/NaN horizontal
    // distance; retain the observable floating-point status of that operation.
    const volatile float vertical_ratio_eager=div(vertical,size);
    const auto vertical_ratio=vertical_ratio_eager,horizontal_ratio=div(horizontal,size);
    auto step=previous<float>(object,0x2a65ec);if(f(0x3b03126f)>step||step>f(0x3d4ccccd))step=f(0x3c83126f);
    const auto gravity=previous<std::uint8_t>(object,0x2a6616)?previous<float>(object,0x2a65f0):1.f;
    float speed=0,vertical_speed=0,moved=0,elapsed=0,height=0,travelled=0,fall=0;
    if(horizontal>0.f){
        for(unsigned iteration=1;;++iteration){
            if(iteration>=500){if(time)*time=1.f;return 0.f;}
            elapsed=add(elapsed,step);
            const volatile float sample=div(mul(previous<float>(object,0x2a65f4),travelled),100.f);
            speed=mul(ballistic_speed(object,sample),100.f);
            vertical_speed=add(mul(speed,vertical_ratio),fall);
            moved=add(moved,mul(mul(speed,horizontal_ratio),step));height=add(height,mul(vertical_speed,step));
            // Both original expressions execute before the final iteration's
            // exit, although their values are not consumed on that exit.
            const volatile float measured=root(add(mul(height,height),mul(moved,moved)));travelled=measured;
            const volatile float fallen=sub(fall,mul(mul(gravity,980.f),step));fall=fallen;
            if(!(horizontal>moved))break;
        }
    }
    const auto excess=div(sub(moved,horizontal),mul(horizontal_ratio,speed));
    const auto result=sub(vertical,sub(height,mul(excess,vertical_speed)));if(time)*time=sub(elapsed,excess);return result;
}
float predict_ballistic_target(AimVector& point,const AimVector& origin,AimBallisticContext& c){
    const auto category=previous<std::uint8_t>(c.object,0x2a655c);float range=category==1||category==5?5000.f:category==12?2500.f:10000.f;
    if(c.metadata.kind==0x26&&static_cast<std::uint32_t>(c.metadata.reserved_08)==0x0f5a4abdu)range=10000.f;
    const auto height=c.view.smoothed_height;
    const AimVector zero{};const AimVector first{range,0,height};
    const AimVector second{range,0,add(ballistic_drop(c.object,first,zero,nullptr),height)};
    const auto slope=div(add(ballistic_drop(c.object,second,zero,nullptr),height),range);
    auto time=div(length(point,origin),80000.f);const auto& velocity=c.motion.velocity;
    auto predicted=[&]{return AimVector{sub(add(mul(time,velocity[0]),point[0]),origin[0]),sub(add(mul(time,velocity[1]),point[1]),origin[1]),sub(add(mul(time,velocity[2]),point[2]),origin[2])};};
    auto delta=predicted();auto horizontal=root(add(mul(delta[1],delta[1]),mul(delta[0],delta[0])));auto tangent=div(delta[2],horizontal);
    auto elevated=div(mul(add(tangent,slope),horizontal),sub(1.f,mul(tangent,slope)));
    const auto correction=sub(ballistic_drop(c.object,{horizontal,0,elevated},zero,&time),sub(elevated,delta[2]));
    delta=predicted();horizontal=root(add(mul(delta[1],delta[1]),mul(delta[0],delta[0])));tangent=div(add(delta[2],correction),horizontal);
    elevated=div(mul(add(tangent,slope),horizontal),sub(1.f,mul(tangent,slope)));
    const auto extra=sub(ballistic_drop(c.object,{horizontal,0,elevated},zero,&time),sub(elevated,delta[2]));
    c.state.vertical_compensation=add(correction,extra);
    point={add(mul(time,velocity[0]),point[0]),add(mul(time,velocity[1]),point[1]),add(c.state.vertical_compensation,add(mul(time,velocity[2]),point[2]))};
    return length(origin,point);
}
float normalize_aim_angle(float value){
    if(-360.f>value){do{value=add(value,360.f);}while(-360.f>value);}
    else while(value>360.f)value=add(value,-360.f);
    return value;
}
float aim_smoothing_scale(AimSmoothingState& state,const ObjectState& object,const config::Storage& options,
                          const FinalControlState& controls,const FinalTargetState& target,const std::int64_t& now){
    const auto amount=current<float>(object,0x2a66dc);if(amount==0.f)return 1.f;
    const auto mode=current<std::uint8_t>(object,0x2a6761);if(!options.values[(mode?0x2a6175:0x2a6176)-0x2a60e0])return 1.f;
    if(mode&&controls.distance_limit>=target.distance&&options.values[0x2a6133-0x2a60e0])return 1.f;
    if(amount==1.f){const auto elapsed=std::bit_cast<std::int64_t>(std::bit_cast<std::uint64_t>(now)-std::bit_cast<std::uint64_t>(state.transition_ticks));if(elapsed>300)return 1.f;
        const auto ticks=_mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),elapsed));return add(div(mul(ticks,f(0x3fbae148)),300.f),f(0x3f0a3d71));}
    state.transition_ticks=now;return sub(f(0x3f0a3d71),mul(sub(1.f,amount),f(0x3fe66666)));
}
}
