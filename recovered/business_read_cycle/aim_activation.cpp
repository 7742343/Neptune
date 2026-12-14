#include "aim_activation.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
float ticks(std::int64_t a){return _mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),a));}
std::int64_t elapsed(std::int64_t a,std::int64_t b){return std::bit_cast<std::int64_t>(std::uint64_t(a)-std::uint64_t(b));}
template<class T>T get(const void* p,std::size_t off){T out;std::memcpy(&out,static_cast<const std::uint8_t*>(p)+off,sizeof(out));return out;}
template<class T>T current(const ObjectState& o,unsigned r){return get<T>(o.current_results.data(),r-0x2a66c1);}
template<class T>T previous(const ObjectState& o,unsigned r){return get<T>(o.previous_config.data(),r-0x2a6559);}
std::int16_t option(const config::Storage& o,unsigned r){return get<std::int16_t>(o.values.data(),r-0x2a60e0);}
bool enabled(const config::Storage& o,unsigned r){return o.values[r-0x2a60e0]!=0;}
std::uint32_t color565(std::uint16_t value){return 0xff000000u|(((value&31u)*255u/31u)<<16)|((((value>>5)&63u)*255u/63u)<<8)|(((value>>11)&31u)*255u/31u);}
}
void activate_aim(AimActivationContext& c,bool held){
    auto& control=c.controller;auto& object=control.object;auto& target=control.target;auto& state=c.state;auto& flags=c.flags;auto& local=c.local;
    const auto& options=control.options;const auto& settings=control.controls;const auto& now=control.frame.time.milliseconds;
    state.original_position=target.position;
    const auto key=[&]{return ui::interaction::combined_key(c.keys,1)!=0;};
    const auto candidate=[&]{return (c.aim.target&&c.selected_valid)||c.vehicle.address||c.projectile.node;};
    const auto positioned=[&]{return get<std::uint64_t>(target.position.data(),0)!=0||std::bit_cast<std::uint32_t>(target.position[2])!=0;};
    const auto allowed=[&]{
        const auto amount=current<float>(object,0x2a66dc);
        return amount>f(0x3f333333)||((current<float>(object,0x2a66e4)>0.f||amount==0.f)&&settings.distance_limit>=target.distance);
    };
    const auto held_gate=[&]{return held||(enabled(options,0x2a6133)&&(current<float>(object,0x2a66e4)>0.f||(current<float>(object,0x2a66dc)==0.f&&key()))&&settings.distance_limit>=target.distance);};
    const auto retain=[&]{if(target.vehicle_selected)flags.vehicle_retained=1;else c.aim.retained=1;local.controller_used=1;local.aim_active=1;};
    const auto controller=[&](float scale){update_aim_controller(control,&local.projected,&local.movement,0,scale,&local.offsets);};
    const auto smoothing=[&]{return aim_smoothing_scale(c.smoothing,object,options,settings,target,now);};
    const auto cone=[&]{
        // XMM13 was set to25 at5DD64 and is not restored before this stage.
        const auto ratio=minimum(div(mul(control.metrics.half_height,3.f),business::field<float>(*c.aim.target,0x250)),25.f);
        return cone_clear(current<AimVector>(object,0x2a673c),target.position,ratio,current<std::array<float,4>>(object,0x2a66fc),c.geometry);
    };
    const auto cone_required=[&]{return previous<std::uint8_t>(object,0x2a655a)&&option(options,0x2a61a6)!=0&&c.aim.target;};
    const auto automatic_fire=[&]{
        const auto special=previous<std::uint8_t>(object,0x2a655a);
        float width;
        if(previous<std::uint8_t>(object,0x2a655b))width=3.f;
        else if(special)width=8.f;
        else if(previous<std::uint8_t>(object,0x2a655c)==13)width=50.f;
        else width=current<std::uint8_t>(object,0x2a6762)?4.f:15.f;
        width=mul(width,1.6f);
        switch(target.selected_bone){
        case 1:width=mul(width,.8f);break;case 5:width=mul(width,.25f);break;case 16:width=mul(width,f(0x3ea8f5c3));break;
        case 88:case 115:width=mul(width,.4f);break;case 89:case 116:case 173:case 179:width=mul(width,.3f);break;
        case 90:case 117:case 174:case 180:width=mul(width,.2f);break;case 101:case 128:width=mul(width,.1f);break;
        case 172:case 178:width=mul(width,.6f);break;default:break;
        }
        if(c.aim.target){if(business::field<std::uint8_t>(*c.aim.target,0x1f))width=mul(width,13.f);else if(business::field<std::uint8_t>(*c.aim.target,0x1e))width=add(width,width);}
        const auto tolerance=maximum(mul(root(add(mul(local.offsets.x,local.offsets.x),mul(local.offsets.y,local.offsets.y))),.75f),width);
        const auto radius=root(add(mul(local.projected[0],local.projected[0]),mul(local.projected[1],local.projected[1])));
        const bool accepted=tolerance>radius||1.f>root(add(mul(local.movement.x,local.movement.x),mul(local.movement.y,local.movement.y)));
        if(!(add(tolerance,tolerance)>radius)&&!(3.f>root(add(mul(local.movement.x,local.movement.x),mul(local.movement.y,local.movement.y)))))state.outside_ticks=now;
        if(!accepted&&elapsed(now,state.outside_ticks)<=500)return;
        const auto waited=ticks(elapsed(now,state.fire_ticks));float delay;
        if(current<std::uint8_t>(object,0x2a6761)||special)delay=45.f;
        else if(60.f>target.distance)delay=add(mul(target.distance,f(0x3fd56042)),200.f);
        else if(120.f>target.distance)delay=add(mul(target.distance,f(0x40554fdf)),100.f);
        else delay=500.f;
        if(!(waited>mul(div(integer(option(options,0x2a618a)),100.f),delay))||flags.fire_latched)return;
        if(special&&option(options,0x2a61a6)!=0&&c.aim.target&&!cone())return;
        flags.fire_active=1;flags.fire_latched=1;
        state.fire_ticks=std::bit_cast<std::int64_t>(std::uint64_t(now)+random_between(control.random_seed,5,10));
        if(previous<std::uint8_t>(object,0x2a655b))flags.trigger_active=1;
    };
    bool run_second=true;
    if(c.aim_enabled){
        flags.vehicle_retained=0;c.aim.retained=0;
        if(!control.camera.detail_enabled&&!c.menu_visible&&previous<std::uint8_t>(object,0x2a6559)){
            if(candidate()&&positioned()&&current<std::uint8_t>(object,0x2a6761)&&allowed()&&held_gate()){
                retain();controller(smoothing());
                if(settings.auto_fire&&(option(options,0x2a60fc)!=1||!key())&&(option(options,0x2a60fe)!=1||!key())){automatic_fire();run_second=false;}
            }
            if(run_second&&!control.camera.detail_enabled&&!c.menu_visible&&previous<std::uint8_t>(object,0x2a6559)&&candidate()&&positioned()&&current<std::uint8_t>(object,0x2a6762)&&allowed()&&!flags.trigger_active&&!flags.trigger_latched&&(!cone_required()||cone())&&held_gate()){
                retain();local.trigger_path=1;float ramp=1.f;
                if(enabled(options,0x2a6177)&&current<std::uint8_t>(object,0x2a6760)!=1){
                    ramp=minimum(div(ticks(elapsed(now,state.ramp_ticks)),500.f),1.f);
                    if(key()){if(!state.ramp_held){state.ramp_ticks=now;state.ramp_held=1;}}else state.ramp_held=0;
                }
                controller(mul(smoothing(),ramp));
                if(settings.auto_fire)automatic_fire();
                else if(previous<std::uint8_t>(object,0x2a655b)&&key()&&!flags.fire_active&&!flags.fire_suppressed)flags.trigger_latched=1;
            }
        }
    }
    if(previous<std::uint8_t>(object,0x2a6559)&&(c.aim.target||c.vehicle.address)&&enabled(options,0x2a60e5)){
        if(!local.controller_used)update_aim_controller(control,nullptr,nullptr,1,1.f,nullptr);
        const AimVector marker{target.position[0],target.position[1],add(target.position[2],control.view.smoothed_height)};
        const AimProjectionContext projection{control.camera,control.projection,control.derived,control.metrics};
        if(project_in_viewport(marker.data(),c.bones.projected,projection)){
            if(!target.vehicle_selected)local.marker_color=color565(static_cast<std::uint16_t>(option(options,0x2a60e8)));
            const auto size=div(mul(mul(control.metrics.ui_scale,2.75f),integer(option(options,0x2a60e6))),100.f);
            draw::op0a(c.writer,c.bones.projected,size,local.marker_color,0);
        }
    }
}
}
