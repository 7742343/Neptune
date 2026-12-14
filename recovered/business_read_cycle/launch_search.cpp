#include "launch_search.hpp"
#include "actor_draw.hpp"
#include "../graphics_math/trig.hpp"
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
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float absolute(float a){return f(std::bit_cast<std::uint32_t>(a)&0x7fffffffu);}
float negative(float a){return f(std::bit_cast<std::uint32_t>(a)^0x80000000u);}
float integer(std::int32_t i){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),i));}
float signed_ticks(std::int64_t a){return _mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),a));}
float ticks(std::uint64_t a){if(a<=0x7fffffffffffffffull)return signed_ticks(static_cast<std::int64_t>(a));const auto half=signed_ticks(static_cast<std::int64_t>((a>>1)|(a&1)));return add(half,half);}
template<class T>T get(const void* p,std::size_t o){T v;std::memcpy(&v,static_cast<const std::uint8_t*>(p)+o,sizeof(v));return v;}
struct Choice {LaunchSearchState& state;const SelectedProjectionState& selected;const AimProjectionContext& projection;const std::uint8_t& allow_selected;};
void consider(void* user,Actor& actor){
    auto& c=*static_cast<Choice*>(user);auto& s=c.state;
    if(!business::field<std::uint8_t>(actor,0x89)||(business::field<std::uint8_t>(actor,0x8d)&&!c.allow_selected)||business::field<std::uint8_t>(actor,0x8e)||business::field<std::uint8_t>(actor,0x255))return;
    const auto point=business::field<AimVector>(actor,0x368);const auto dx=sub(c.selected.position[0],point[0]),dy=sub(c.selected.position[1],point[1]);
    if(root(add(mul(dx,dx),mul(dy,dy)))>s.distance_limit)return;
    if(s.preferred_identity){if(business::field<std::uint32_t>(actor,8)!=s.preferred_identity)return;s.best_metric=0;s.candidate=&actor;return;}
    draw::Point screen;project_clamped(point.data(),screen,0,c.projection.camera,c.projection.projection,c.projection.metrics);
    const auto metric=absolute(sub(screen.x,c.projection.metrics.half_width));
    if(s.best_metric>metric&&mul(c.projection.metrics.half_width,.15f)>metric){s.best_metric=metric;s.candidate=&actor;}
}
void keep(void* user,float pitch,float){auto& s=*static_cast<LaunchSearchState*>(user);if(s.lowest_pitch>pitch)s.lowest_pitch=pitch;if(pitch>s.highest_pitch)s.highest_pitch=pitch;}
struct Domain {float pitch,yaw,pitch_extent,yaw_extent,increment;std::int32_t count;const std::int32_t* order;};
constexpr std::int32_t nine[]{4,3,5,2,6,1,7,0,8},thirteen[]{6,5,7,4,8,3,9,2,10,1,11,0,12};
std::int32_t movement_step(float raw,float bounded,float desired){
    const auto magnitude=absolute(raw);float rounded;
    if(magnitude>1.f)rounded=_mm_cvtss_f32(_mm_round_ps(_mm_set_ss(magnitude),8));
    else {if(bounded==desired)return 0;rounded=_mm_cvtss_f32(_mm_round_ps(_mm_set_ss(magnitude),10));}
    return _mm_cvttss_si32(_mm_set_ss(mul(rounded,integer(0.f>raw?-1:1))));
}
}
void search_trajectory_launch(LaunchPreviewContext& c,LaunchSearchRetention& retention,LaunchSearchState& s,const std::uint8_t& allow_selected){
    auto& preparation=c.preparation;auto& common=preparation.common;auto& activation=common.activation;auto& controller=activation.controller;const auto& p=preparation.local.parameters;
    const auto& options=controller.options;const auto enabled=[&](unsigned r){return options.values[r-0x2a60e0]!=0;};const auto word=[&](unsigned r){return get<std::int16_t>(options.values.data(),r-0x2a60e0);};
    if(!enabled(0x2a615a)||!preparation.local.valid||!preparation.local.enabled||preparation.origin.frozen||common.state.expired)return;
    const bool manual=ui::interaction::combined_key(activation.keys,0x51)||ui::interaction::combined_key(activation.keys,0x45);
    if(manual){retention.identity=0;retention.stamp=0;}
    s.preferred_identity=manual?0:retention.identity;s.candidate=nullptr;s.best_metric=f(0x7f7fffff);s.distance_limit=mul(integer(word(0x2a6116)),100.f);
    const AimProjectionContext projection{controller.camera,controller.projection,controller.derived,controller.metrics};Choice choice{s,common.selected,projection,allow_selected};business::visit(preparation.actors,{&choice,consider});
    std::int32_t index=-1;if(s.candidate)for(std::int32_t i=0;i<p.target_count;++i)if(p.targets[i].padding==business::field<std::uint32_t>(*s.candidate,8)){index=i;break;}
    bool found=false;
    if(index>=0){
        const auto& target=p.targets[index];const auto dx=sub(p.origin[0],target.first[0]),dy=sub(p.origin[1],target.first[1]);
        const auto step=maximum(.4f,minimum(2.5f,div(50.f,maximum(mul(root(add(mul(dy,dy),mul(dx,dx))),.01f),1.f))));
        const auto extent=add(step,step),increment=mul(step,.5f);const AimVector points[]{p.mode==2||p.mode==4?target.third:target.second,target.first};float pitch=0,yaw=0;
        for(const auto& point:points){
            if(found)break;
            const auto direction=remaining_task_stages::rotation_math::arctangent2(sub(point[1],p.origin[1]),sub(point[0],p.origin[0]));
            auto speed=add(add(mul(graphics_math::sine(direction),p.velocity[1]),mul(graphics_math::cosine(direction),p.velocity[0])),p.speed);
            if(mul(p.speed,.1f)>speed)speed=p.speed;
            s.lowest_pitch=f(0x7f7fffff);s.highest_pitch=f(0xff7fffff);float solution_yaw=0;
            const bool solved=launch_candidates(p.origin,point,speed,p.gravity,solution_yaw,{&s,keep});std::array<Domain,3> domains;unsigned count=0;
            if(solved){
                if(s.lowest_pitch!=f(0x7f7fffff))domains[count++]={s.lowest_pitch,solution_yaw,extent,extent,increment,9,nine};
                if(s.highest_pitch!=f(0xff7fffff)&&s.highest_pitch>add(s.lowest_pitch,.001f))domains[count++]={s.highest_pitch,solution_yaw,extent,extent,increment,9,nine};
            }
            domains[count++]={45.f,mul(direction,f(0x42652ee1)),0,3.f,.5f,13,thirteen};
            for(unsigned k=0;k<count&&!found;++k){const auto& d=domains[k];
                for(std::int32_t i=0;i<d.count&&!found;++i){
                    const auto candidate_pitch=mul(d.pitch_extent==0.f?d.pitch:add(sub(mul(integer(d.order[i]),d.increment),d.pitch_extent),d.pitch),f(0x3c8efa35));
                    for(std::int32_t j=0;j<d.count&&!found;++j){const auto candidate_yaw=mul(add(sub(mul(integer(d.order[j]),d.increment),d.yaw_extent),d.yaw),f(0x3c8efa35));
                        if(trajectory::reaches(p,target,candidate_pitch,candidate_yaw,0,c.hits,activation.geometry)){found=true;pitch=candidate_pitch;yaw=candidate_yaw;}
                    }
                    if(d.pitch_extent==0.f)break;
                }
            }
        }
        if(found){s.solution_identity=target.padding;s.solution_pitch=pitch;s.solution_yaw=yaw;s.solution_point=target.first;s.projected_valid=project_launch_marker(pitch,yaw,s.projected,projection);}
    }
    bool retained=false;
    if(!manual){
        if(retention.identity){
            if(found&&s.solution_identity==retention.identity){s.retained_pitch=s.solution_pitch;s.retained_yaw=s.solution_yaw;s.retained_point=s.solution_point;retained=true;retention.stamp=0;}
            else{
                const auto now=static_cast<std::uint64_t>(controller.frame.time.milliseconds);if(!retention.stamp)retention.stamp=now;
                if(std::bit_cast<std::int64_t>(now-retention.stamp)<=500)retained=true;
                else{retention.identity=0;retention.stamp=0;}
            }
        }
        if(!retention.identity&&found&&s.projected_valid){s.retained_pitch=s.solution_pitch;s.retained_yaw=s.solution_yaw;s.retained_point=s.solution_point;retention.identity=s.solution_identity;retention.stamp=0;retained=true;}
    }
    const auto& metrics=controller.metrics;auto& writer=activation.writer;
    if(found&&s.projected_valid)draw::op09(writer,s.projected,mul(metrics.ui_scale,18.f),0xffe5f2f1,0,mul(metrics.ui_scale,2.f));
    if(!retained)return;
    draw::Point point;if(project_launch_marker(s.retained_pitch,s.retained_yaw,point,projection))draw::op0a(writer,point,mul(mul(metrics.ui_scale,18.f),.35f),0xff8bc8ab,0);
    if(!retention.identity||retention.stamp||manual||!ui::interaction::combined_key(activation.keys,word(0x2a615e)))return;
    common.local.controller_used=1;const auto rotation=get<AimVector>(controller.camera.rotation.data(),0);const auto radians=f(0x3c8efa35);
    auto x=sub(s.retained_yaw,mul(rotation[1],radians));if(x>f(0x40490fdb))x=add(x,f(0xc0c90fdb));else if(f(0xc0490fdb)>x)x=add(x,f(0x40c90fdb));
    auto y=sub(s.retained_pitch,mul(add(rotation[0],15.f),radians));x=mul(x,f(0x42652ee1));y=mul(y,f(0x42652ee1));auto& control=controller.state;
    const auto elapsed=mul(minimum(sub(f(controller.frame.world.fallback_count),control.last_world_time),f(0x3c888889)),26.f);
    const auto lx=mul(minimum(5.5f,add(mul(absolute(x),.2f),1.f)),div(mul(integer(word(0x2a6140)),elapsed),100.f));
    const auto ly=mul(minimum(5.5f,add(mul(absolute(y),.2f),1.f)),div(mul(integer(word(0x2a6142)),elapsed),100.f));
    const auto bounded_y=negative(ly)>y?negative(ly):minimum(ly,y),bounded_x=negative(lx)>x?negative(lx):minimum(lx,x);
    const auto ux=controller.derived.movement[0],uy=controller.derived.movement[1];const auto raw_x=div(bounded_x,ux),raw_y=div(negative(bounded_y),uy);
    const auto step_x=movement_step(raw_x,bounded_x,x),step_y=movement_step(raw_y,bounded_y,y);
    if(step_x==0&&step_y==0)return;
    const auto delta=ticks(controller.camera.stamp-control.last_stamp);const auto product=std::bit_cast<std::int32_t>(std::uint32_t(std::int32_t(word(0x2a60fa)))*controller.timing_rate);const auto interval=div(integer(product),144.f);
    if(!(delta>=interval))return;
    const auto change=add(absolute(sub(rotation[0],control.last_rotation[0])),absolute(sub(rotation[1],control.last_rotation[1])));
    if(change>=mul(minimum(ux,uy),f(0x3efae148))||ticks(controller.camera.stamp-control.last_stamp)>=add(interval,interval)){
        control.pending[0]=std::bit_cast<std::int32_t>(std::uint32_t(control.pending[0])+std::uint32_t(step_x));control.pending[1]=std::bit_cast<std::int32_t>(std::uint32_t(control.pending[1])+std::uint32_t(step_y));
        control.last_world_time=f(controller.frame.world.fallback_count);control.last_rotation=rotation;control.last_stamp=controller.camera.stamp;
    }
}
}
