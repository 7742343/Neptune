#include "direct_launch.hpp"
#include "post_primary.hpp"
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
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float absolute(float a){return f(std::bit_cast<std::uint32_t>(a)&0x7fffffffu);}
float negative(float a){return f(std::bit_cast<std::uint32_t>(a)^0x80000000u);}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
float signed_ticks(std::int64_t a){return _mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),a));}
float ticks(std::uint64_t a){if(a<=0x7fffffffffffffffull)return signed_ticks(static_cast<std::int64_t>(a));const auto half=signed_ticks(static_cast<std::int64_t>((a>>1)|(a&1)));return add(half,half);}
template<class T>T get(const void* p,std::size_t o){T v;std::memcpy(&v,static_cast<const std::uint8_t*>(p)+o,sizeof(v));return v;}
template<class T>T current(const ObjectState& s,unsigned r){return get<T>(s.current_results.data(),r-0x2a66c1);}
std::int16_t option(const config::Storage& o,unsigned r){return get<std::int16_t>(o.values.data(),r-0x2a60e0);}
bool enabled(const config::Storage& o,unsigned r){return o.values[r-0x2a60e0]!=0;}
void keep(void* user,float pitch,float time){keep_launch_extrema(*static_cast<LaunchPitchRange*>(user),pitch,time);}
}
void keep_launch_extrema(LaunchPitchRange& s,float pitch,float time){
    if(pitch>s.highest){s.highest=pitch;s.high_time=time;}
    if(s.lowest>pitch){s.lowest=pitch;s.low_time=time;}
}
bool prepare_direct_launch(DirectLaunchContext& c){
    auto& a=c.activation;auto& controller=a.controller;auto& s=c.state;auto& v=c.local;
    const auto& o=controller.options;auto& aim=a.aim;const auto& object=controller.object;
    aim.retained_horizontal=0;v.controller_used=a.local.controller_used;
    if(enabled(o,0x2a6160)||controller.camera.detail_enabled||a.menu_visible||object.previous_config[3]!=10)return false;
    const auto mode=current<std::uint8_t>(object,0x2a66d0);if(mode!=1&&mode!=2)return false;
    const auto id=static_cast<std::uint32_t>(controller.metadata.reserved_08);float speed=2120.f;
    switch(id){
        case 0x06a2aa10:v.limit=5.f;break;
        case 0x113deb9e:case 0x4f4e5b1c:v.limit=10.f;break;
        case 0xd0c03eee:v.limit=2.5f;break;
        case 0xe5cd38d7:v.limit=5.f;speed=1484.f;break;
        default:return false;
    }
    const auto rotation=get<AimVector>(controller.camera.rotation.data(),0);const auto radians=f(0x3c8efa35);
    const auto yaw=mul(rotation[1],radians),pitch=mul(add(rotation[0],15.f),radians);
    const auto& actor=*controller.frame.selection.actor;
    const auto local=business::field<AimVector>(actor,0x2f0);const auto matrix=business::field<std::array<float,16>>(actor,0x1f8);
    matrix_point(v.origin.data(),local.data(),matrix.data());bool descending=true;
    if(aim.target){
        if(!ui::interaction::combined_key(a.keys,0x51)&&!ui::interaction::combined_key(a.keys,0x45))aim.retained_horizontal=1;
        v.target=business::field<AimVector>(*aim.target,0x368);
        if(id==0x06a2aa10||id==0xd0c03eee)v.target[2]=add(v.target[2],180.f);
        s.solutions={f(0xff7fffff),f(0x7f7fffff),0,0};float solution_yaw=0;
        if(!launch_candidates(v.origin,v.target,speed,980.f,solution_yaw,{&s.solutions,keep})||s.solutions.highest==f(0xff7fffff))s.solutions={45.f,45.f,0,0};
        const bool high=ui::interaction::combined_key(a.keys,option(o,0x2a6152));
        const auto desired=mul(high?s.solutions.highest:s.solutions.lowest,radians),time=high?s.solutions.high_time:s.solutions.low_time;
        if(!(0.f>=desired))descending=time>div(mul(graphics_math::sine(desired),speed),980.f);
        if(enabled(o,0x2a614c)&&!s.expired&&aim.retained_horizontal&&ui::interaction::combined_key(a.keys,option(o,0x2a6150))){
            v.controller_used=1;
            auto x=sub(mul(solution_yaw,radians),yaw);
            if(x>f(0x40490fdb))x=add(x,f(0xc0c90fdb));else if(f(0xc0490fdb)>x)x=add(x,f(0x40c90fdb));
            const auto dx=sub(v.origin[0],v.target[0]),dy=sub(v.origin[1],v.target[1]);
            s.scalar=aim_arctangent(div(100.f,root(add(mul(dy,dy),mul(dx,dx)))));
            if(s.scalar>absolute(x))x=0;else x=add(x,mul(integer(x>0.f?-1:1),s.scalar));
            auto y=sub(desired,pitch);
            if(f(0x3ae4c388)>absolute(y))y=0;else y=add(y,mul(y>0.f?-.1f:.1f,radians));
            x=mul(x,f(0x42652ee1));y=mul(y,f(0x42652ee1));
            auto& control=controller.state;
            //5B4FD/5B52B initializes RBP+34 to18, consumed at5F927.
            const auto elapsed=mul(minimum(sub(f(controller.frame.world.fallback_count),control.last_world_time),f(0x3c888889)),18.f);
            const auto lx=mul(minimum(5.5f,add(mul(absolute(x),.2f),1.f)),div(mul(integer(option(o,0x2a6140)),elapsed),100.f));
            const auto ly=mul(minimum(5.5f,add(mul(absolute(y),.2f),1.f)),div(mul(integer(option(o,0x2a6142)),elapsed),100.f));
            const auto bounded_y=negative(ly)>y?negative(ly):minimum(ly,y),bounded_x=negative(lx)>x?negative(lx):minimum(lx,x);
            const auto ux=controller.derived.movement[0],uy=controller.derived.movement[1];
            const auto step_y=_mm_cvttss_si32(_mm_round_ps(_mm_set_ss(div(negative(bounded_y),uy)),8));
            const auto step_x=_mm_cvttss_si32(_mm_round_ps(_mm_set_ss(div(bounded_x,ux)),8));
            if(step_x!=0||step_y!=0){
                const auto delta=ticks(controller.camera.stamp-control.last_stamp);
                const auto product=std::bit_cast<std::int32_t>(std::uint32_t(std::int32_t(option(o,0x2a60fa)))*controller.timing_rate);
                const auto interval=div(integer(product),144.f);
                if(delta>=interval){
                    const auto change=add(absolute(sub(rotation[0],control.last_rotation[0])),absolute(sub(rotation[1],control.last_rotation[1])));
                    if(change>=mul(minimum(ux,uy),f(0x3efae148))||ticks(controller.camera.stamp-control.last_stamp)>=add(interval,interval)){
                        control.pending[0]=std::bit_cast<std::int32_t>(std::uint32_t(control.pending[0])+std::uint32_t(step_x));
                        control.pending[1]=std::bit_cast<std::int32_t>(std::uint32_t(control.pending[1])+std::uint32_t(step_y));
                        control.last_world_time=f(controller.frame.world.fallback_count);control.last_rotation=rotation;control.last_stamp=controller.camera.stamp;
                    }
                }
            }
        }
    }else v.target[2]=c.selected.position[2];
    const auto horizontal=mul(graphics_math::cosine(pitch),speed);
    s.velocity[0]=mul(graphics_math::cosine(yaw),horizontal);s.velocity[1]=mul(graphics_math::sine(yaw),horizontal);s.velocity[2]=mul(graphics_math::sine(pitch),speed);
    const auto increment=f(0x3c83126f);v.time=increment;
    do{
        v.endpoint[1]=add(mul(v.time,s.velocity[1]),v.origin[1]);v.endpoint[0]=add(mul(v.time,s.velocity[0]),v.origin[0]);
        v.endpoint[2]=sub(add(mul(v.time,s.velocity[2]),v.origin[2]),mul(mul(v.time,490.f),v.time));
        if(!aim.target){if(v.target[2]>=v.endpoint[2])break;}
        else if(!descending){if(v.endpoint[2]>=v.target[2])break;}
        else if(v.time>div(mul(graphics_math::sine(pitch),speed),980.f)&&v.target[2]>=v.endpoint[2])break;
        v.time=add(v.time,increment);
    }while(v.time<=v.limit);
    return true;
}
}
