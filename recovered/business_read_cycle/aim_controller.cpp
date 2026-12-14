#include "aim_controller.hpp"
#include "../remaining_task_stages/rotation_math.hpp"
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
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float absolute(float x){return f(std::bit_cast<std::uint32_t>(x)&0x7fffffffu);}
float negative(float x){return f(std::bit_cast<std::uint32_t>(x)^0x80000000u);}
float integer(std::int32_t x){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),x));}
float ticks(std::int64_t x){return _mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),x));}
std::int64_t elapsed(std::int64_t now,std::int64_t before){return std::bit_cast<std::int64_t>(std::uint64_t(now)-std::uint64_t(before));}
float unsigned_ticks(std::uint64_t x){if(x<=0x7fffffffffffffffull)return ticks(static_cast<std::int64_t>(x));const auto half=ticks(static_cast<std::int64_t>((x>>1)|(x&1)));return add(half,half);}
template<class T>T get(const void* bytes,std::size_t off){T out;std::memcpy(&out,static_cast<const std::uint8_t*>(bytes)+off,sizeof(out));return out;}
template<class T>T current(const ObjectState& o,unsigned r){return get<T>(o.current_results.data(),r-0x2a66c1);}
template<class T>T previous(const ObjectState& o,unsigned r){return get<T>(o.previous_config.data(),r-0x2a6559);}
std::int16_t option(const config::Storage& o,unsigned r){return get<std::int16_t>(o.values.data(),r-0x2a60e0);}
bool enabled(const config::Storage& o,unsigned r){return o.values[r-0x2a60e0]!=0;}
float advance_angle(float old,std::uint32_t& seed){const auto random=random_between(seed,1,3);return normalize_aim_angle(add(add(old,f(0x40490fdb)),mul(ticks(random),f(0x3ec90fdb))));}
draw::Point interpolated(draw::Point current,draw::Point previous,float time,float duration){return {add(div(mul(sub(current.x,previous.x),time),duration),previous.x),add(div(mul(sub(current.y,previous.y),time),duration),previous.y)};}
std::int32_t movement_integer(float limited,float desired,float units){
    const auto delta=div(limited,units),magnitude=absolute(delta);float rounded;
    if(.5f>magnitude){if(limited==desired)return 0;rounded=_mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(magnitude),10));}
    else rounded=_mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(magnitude),8));
    return _mm_cvttss_si32(_mm_set_ss(mul(integer(0.f>delta?-1:1),rounded)));
}
}
void update_aim_controller(AimControllerContext& c,AimVector* projected,draw::Point* movement,std::uint8_t projection_only,float scale,draw::Point* offsets){
    auto& state=c.state;auto& target=c.target;const auto& options=c.options;const auto now=c.frame.time.milliseconds;
    if(c.path_warning){const std::uint32_t zero=0;std::memcpy(c.object.current_results.data()+0x2a66dc-0x2a66c1,&zero,4);}
    AimBallisticContext ballistic{c.object,c.view,c.metadata,c.target_motion,c.prediction};
    const auto weapon_origin=current<AimVector>(c.object,0x2a673c);
    const auto distance=predict_ballistic_target(target.position,weapon_origin,ballistic);
    const auto ratio=div(c.projection.x_scale,c.metrics.half_width);
    auto width=div(12.f,ratio),shape=div(integer(option(options,0x2a614a)),100.f);
    if(shape<0.f){width=div(width,ratio);shape=mul(add(shape,1.f),sub(ratio,1.f));}
    else shape=mul(div(sub(ratio,1.f),ratio),shape);
    const auto factor=mul(add(shape,1.f),width),smoothing=target.auxiliary?1.5f:c.controls.smoothing;
    const auto time=minimum(sub(f(c.frame.world.fallback_count),state.last_world_time),f(0x3c888889));
    const volatile float distance_setting=div(integer(option(options,0x2a6146)),100.f);
    float weight;
    if(distance>2500.f)weight=1.f;
    else{
        if(distance>1500.f)weight=div(mul(sub(2500.f,distance),.4f),1500.f);
        else if(distance>600.f)weight=add(div(mul(sub(1500.f,distance),1.6f),900.f),.4f);
        else weight=add(div(mul(sub(600.f,distance),3.f),600.f),2.f);
        weight=add(mul(weight,distance_setting),1.f);
    }
    const volatile float initial_limit=mul(mul(mul(smoothing,factor),time),weight);
    const auto camera_rotation=get<AimVector>(c.camera.rotation.data(),0),camera_position=get<AimVector>(c.camera.position.data(),0);
    AimVector rotation=camera_rotation,origin=camera_position;
    if(current<float>(c.object,0x2a66dc)>.7f){
        const auto q=current<std::array<float,4>>(c.object,0x2a66fc);
        const auto size=root(add(add(add(mul(q[0],q[0]),mul(q[1],q[1])),mul(q[2],q[2])),mul(q[3],q[3])));
        if(f(0x38d1b717)>absolute(sub(size,1.f)))remaining_task_stages::rotation_math::quaternion_to_euler(q.data(),rotation.data());
        else if(current<std::uint8_t>(c.object,0x2a66c1)){rotation[0]=current<float>(c.object,0x2a66c4);rotation[1]=current<float>(c.object,0x2a66c8);}
        rotation[2]=camera_rotation[2];origin=weapon_origin;
    }
    std::array<float,16> matrix;euler_matrix(rotation.data(),matrix.data());
    const AimVector relative{sub(target.position[0],origin[0]),sub(target.position[1],origin[1]),sub(target.position[2],origin[2])};
    AimVector local;matrix_point(local.data(),relative.data(),matrix.data());if(projected)*projected=local;
    const auto lead=target.auxiliary?f(0x3c656042):f(0x3be56042);
    for(unsigned j=0;j<3;++j)target.position[j]=add(target.position[j],mul(lead,c.target_motion.velocity[j]));
    const volatile float first_x=aim_arctangent(div(local[0],local[2])),first_y=aim_arctangent(div(local[1],local[2]));
    const auto units=c.derived.movement;
    if(movement)*movement={div(mul(first_x,f(0x42652ee1)),units[0]),div(mul(negative(first_y),f(0x42652ee1)),units[1])};
    if(projection_only)return;
    float x=local[0],y=local[1];const bool firing=current<std::uint8_t>(c.object,0x2a6761)!=0;
    if(firing)y=add(y,-5.f);
    if(offsets)*offsets={0,0};
    if(!target.auxiliary){
        if(firing&&option(options,0x2a6184)!=0){
            auto& circle=state.circle;
            if(elapsed(now,circle.ticks)>300){circle.ticks=now;circle.previous=circle.current;circle.angle=advance_angle(circle.angle,c.random_seed);
                const auto amount=root(integer(option(options,0x2a6184))),sine=graphics_math::sine(circle.angle),cosine=graphics_math::cosine(circle.angle);
                const auto a=mul(amount,sine),b=mul(amount,cosine);
                circle.current={div(mul(add(a,a),local[2]),c.projection.x_scale),div(mul(add(b,b),local[2]),c.projection.x_scale)};
            }
            const auto jitter=interpolated(circle.current,circle.previous,ticks(elapsed(now,circle.ticks)),300.f);
            x=add(local[0],jitter.x);y=add(y,jitter.y);offsets->x=add(circle.current.x,offsets->x);offsets->y=add(circle.current.y,offsets->y);
        }
        draw::Point amplitude{0,0};
        if(firing)amplitude={integer(option(options,0x2a617a)),integer(option(options,0x2a617c))};
        else if(!previous<std::uint8_t>(c.object,0x2a655b)){
            if(previous<std::uint8_t>(c.object,0x2a655a))amplitude.x=amplitude.y=integer(option(options,0x2a6180));
            else if(current<std::uint8_t>(c.object,0x2a6762))amplitude.x=amplitude.y=integer(option(options,0x2a617e));
        }
        if(c.controls.auto_fire){amplitude.x=mul(amplitude.x,.5f);amplitude.y=mul(amplitude.y,.5f);}
        float bone_factor=1.f;bool scaled=true;
        switch(target.selected_bone){
        case 1:bone_factor=.8f;break;case 5:bone_factor=.25f;break;case 16:bone_factor=f(0x3ea8f5c3);break;
        case 88:case 115:bone_factor=.4f;break;case 89:case 116:case 173:case 179:bone_factor=.3f;break;
        case 90:case 117:case 174:case 180:bone_factor=.2f;break;case 101:case 128:bone_factor=.1f;break;
        case 172:case 178:bone_factor=.6f;break;default:scaled=false;break;
        }
        if(scaled){amplitude.x=mul(amplitude.x,bone_factor);amplitude.y=mul(amplitude.y,bone_factor);}
        if(std::bit_cast<std::uint64_t>(amplitude)!=0){auto& jitter=state.offset;
            if(elapsed(now,jitter.ticks)>400||jitter.amplitude.x!=amplitude.x||jitter.amplitude.y!=amplitude.y){
                jitter.ticks=now;jitter.previous=jitter.current;jitter.angle=advance_angle(jitter.angle,c.random_seed);
                const auto sine=graphics_math::sine(jitter.angle),cosine=graphics_math::cosine(jitter.angle);
                jitter.current={mul(sine,amplitude.x),mul(cosine,amplitude.y)};jitter.amplitude=amplitude;
            }
            const auto offset=interpolated(jitter.current,jitter.previous,ticks(elapsed(now,jitter.ticks)),400.f);
            x=add(x,offset.x);y=add(y,offset.y);offsets->x=add(jitter.current.x,offsets->x);offsets->y=add(jitter.current.y,offsets->y);
        }
    }
    const auto desired_x=mul(aim_arctangent(div(x,local[2])),f(0x42652ee1));
    const auto desired_y=mul(negative(aim_arctangent(div(y,local[2]))),f(0x42652ee1));
    const auto acceleration=div(integer(option(options,0x2a6144)),100.f);
    float sx,sy;
    if(0.f>acceleration){sx=maximum(add(mul(mul(absolute(desired_x),f(0x3c75c28f)),acceleration),1.f),.2f);sy=maximum(add(mul(mul(absolute(desired_y),f(0x3c75c28f)),acceleration),1.f),.2f);}
    else{sx=minimum(3.f,add(mul(mul(absolute(desired_x),.2f),acceleration),1.f));sy=minimum(3.f,add(mul(mul(absolute(desired_y),.2f),acceleration),1.f));}
    auto limit_x=mul(initial_limit,sx),limit_y=mul(initial_limit,sy);
    constexpr double epsilon=std::bit_cast<double>(std::uint64_t{0x3eb0c6f7a0b5ed8d});
    if(static_cast<double>(limit_x)>epsilon&&static_cast<double>(limit_y)>epsilon){const auto ax=absolute(x),ay=absolute(y);const auto ratio_limit=maximum(div(ay,limit_y),div(ax,limit_x));limit_x=div(ax,ratio_limit);limit_y=div(ay,ratio_limit);}
    if(enabled(options,0x2a6178)){
        auto& jitter=state.speed;
        if(elapsed(now,jitter.ticks)>150){jitter.ticks=now;jitter.previous=jitter.current;jitter.angle.x=advance_angle(jitter.angle.x,c.random_seed);jitter.current.x=mul(graphics_math::sine(jitter.angle.x),.2f);jitter.angle.y=advance_angle(jitter.angle.y,c.random_seed);jitter.current.y=mul(graphics_math::sine(jitter.angle.y),.2f);}
        const auto offset=interpolated(jitter.current,jitter.previous,ticks(elapsed(now,jitter.ticks)),150.f);limit_x=mul(limit_x,add(offset.x,1.f));limit_y=mul(limit_y,add(offset.y,1.f));
    }
    const AimVector velocity{sub(c.target_motion.velocity[0],c.selected_motion.velocity[0]),sub(c.target_motion.velocity[1],c.selected_motion.velocity[1]),sub(c.target_motion.velocity[2],c.selected_motion.velocity[2])};
    limit_x=mul(limit_x,scale);limit_y=mul(limit_y,scale);
    const auto displacement=angular_displacement(target.position,velocity,camera_position,c.projection.matrix);
    if((desired_x>=0.f&&displacement.x>0.f)||(desired_x<=0.f&&displacement.x<0.f)){
        const auto amount=target.auxiliary?2.f:mul(div(integer(option(options,0x2a6148)),100.f),1.1f);limit_x=add(limit_x,mul(absolute(mul(time,displacement.x)),amount));
    }
    if((desired_y<=0.f&&displacement.y>0.f)||(desired_y>=0.f&&displacement.y<0.f)){
        const auto amount=target.auxiliary?2.f:mul(div(integer(option(options,0x2a6148)),100.f),1.1f);limit_y=add(limit_y,mul(absolute(mul(time,displacement.y)),amount));
    }
    const auto bounded_x=negative(limit_x)>desired_x?negative(limit_x):minimum(limit_x,desired_x),bounded_y=negative(limit_y)>desired_y?negative(limit_y):minimum(limit_y,desired_y);
    const auto step_x=movement_integer(bounded_x,desired_x,units[0]),step_y=movement_integer(bounded_y,desired_y,units[1]);
    if((step_x==0&&step_y==0)||!devices::check(c.device,c.device_environment,0))return;
    const auto delta=unsigned_ticks(c.camera.stamp-state.last_stamp);
    const auto interval=option(options,0x2a60fa);
    const auto product=std::bit_cast<std::int32_t>(std::uint32_t(std::int32_t(interval))*std::uint32_t(c.timing_rate));
    if(!(delta>=div(integer(product),144.f)))return;
    const auto rotation_change=add(absolute(sub(camera_rotation[1],state.last_rotation[1])),absolute(sub(camera_rotation[0],state.last_rotation[0])));
    if(!(rotation_change>=mul(minimum(units[0],units[1]),f(0x3efae148)))){
        if(!(unsigned_ticks(c.camera.stamp-state.last_stamp)>=div(mul(mul(integer(interval),1.5f),integer(std::bit_cast<std::int32_t>(c.timing_rate))),144.f)))return;
    }
    state.pending[0]=std::bit_cast<std::int32_t>(std::uint32_t(state.pending[0])+std::uint32_t(step_x));
    state.pending[1]=std::bit_cast<std::int32_t>(std::uint32_t(state.pending[1])+std::uint32_t(step_y));
    state.last_world_time=f(c.frame.world.fallback_count);state.last_rotation=camera_rotation;state.last_stamp=c.camera.stamp;
}
}
