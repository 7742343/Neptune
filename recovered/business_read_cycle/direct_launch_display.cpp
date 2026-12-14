#include "direct_launch.hpp"
#include "direct_launch_text.hpp"
#include "actor_projection.hpp"
#include "../draw_commands/formatted_text.hpp"
#include "../text_format/text_format.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float absolute(float a){return std::bit_cast<float>(std::bit_cast<std::uint32_t>(a)&0x7fffffffu);}
template<class T>T get(const void* p,std::size_t o){T v;std::memcpy(&v,static_cast<const std::uint8_t*>(p)+o,sizeof(v));return v;}
}
void display_direct_launch(DirectLaunchContext& c,DirectLaunchDisplayState& display,std::int32_t language){
    auto& a=c.activation;auto& controller=a.controller;auto& s=c.state;auto& v=c.local;auto& writer=a.writer;
    const auto& o=controller.options;const auto enabled=[&](unsigned r){return o.values[r-0x2a60e0]!=0;};
    const auto control=enabled(0x2a614c);const auto show=[&](unsigned r){return (enabled(r)&&control)||(enabled(r+1)&&!control);};
    const auto& metrics=controller.metrics;auto& projected=a.bones.projected;
    const auto project=[&](const AimVector& point){
        s.scalar=point_screen_size(point.data(),20.f,controller.camera,controller.projection);if(s.scalar>50.f)s.scalar=50.f;
        const auto margin=add(add(add(mul(metrics.ui_scale,180.f),add(metrics.font_sizes[3],2.f)),4.f),s.scalar);
        project_clamped(point.data(),projected,margin,controller.camera,controller.projection,metrics);
    };
    if(show(0x2a6156)){
        project(v.endpoint);if(mul(metrics.width,.125f)>absolute(sub(projected.x,metrics.half_width)))draw::op09(writer,projected,s.scalar,0xff4513d7,0,2.f);
        if(a.aim.target){project(v.target);if(mul(metrics.width,.25f)>absolute(sub(projected.x,metrics.half_width)))draw::op09(writer,projected,s.scalar,0xff3f951d,0,4.f);}
    }
    if(show(0x2a6158)){
        project(v.target);std::uint32_t color=0xff3f951d;
        if(a.aim.target){
            const auto dx=sub(v.origin[0],v.endpoint[0]),dy=sub(v.origin[1],v.endpoint[1]);
            const auto tx=sub(v.origin[0],v.target[0]),ty=sub(v.origin[1],v.target[1]);
            s.velocity[0]=root(add(mul(dy,dy),mul(dx,dx)));s.velocity[1]=root(add(mul(ty,ty),mul(tx,tx)));s.velocity[2]=absolute(sub(s.velocity[0],s.velocity[1]));
            if(!(80.f>=s.velocity[2])){
                const auto arg=std::bit_cast<std::uint64_t>(static_cast<double>(div(s.velocity[2],100.f)));
                if(s.velocity[0]>s.velocity[1]){text::format(display.text.data(),launch_text::over[language],&arg);color=0xff00e6fe;}
                else{text::format(display.text.data(),launch_text::shortfall[language],&arg);color=0xff4119ed;}
            }else text::format(display.text.data(),launch_text::matched[language],nullptr);
        }
        const auto dx=sub(v.origin[0],v.endpoint[0]),dy=sub(v.origin[1],v.endpoint[1]);
        const auto distance=div(root(add(mul(dy,dy),mul(dx,dx))),100.f);
        const std::uint64_t args[]{std::bit_cast<std::uint64_t>(static_cast<double>(distance)),reinterpret_cast<std::uint64_t>(display.text.data())};
        draw::formatted_text(writer,{add(projected.x,20.f),sub(projected.y,30.f)},color,0xff222222,0,metrics.font_sizes[3],0x200,a.aim.target?u"%0.1f[%s]":u"%0.1f",args);
    }
    const auto mode=get<std::uint8_t>(controller.object.current_results.data(),0x2a66d0-0x2a66c1);
    if(mode!=2){s.expired=0;return;}
    const auto time=add(v.time,std::bit_cast<float>(0x3ee66666u));
    const auto age=get<float>(controller.object.current_results.data(),0x2a66d4-0x2a66c1);
    if(show(0x2a6154)){
        const auto width=mul(metrics.height_scale,120.f),height=mul(metrics.height_scale,6.f);
        const draw::Point first{sub(metrics.half_width,mul(width,.5f)),add(mul(metrics.height_scale,50.f),metrics.half_height)};
        draw::op08(writer,{sub(first.x,2.f),sub(first.y,2.f)},{add(add(first.x,width),2.f),add(add(first.y,height),2.f)},0xffe5f2f1,0,0);
        draw::op08(writer,first,{add(div(mul(sub(v.limit,age),width),v.limit),first.x),add(first.y,height)},0xff4513d7,0,0);
        const draw::Point marker{add(first.x,div(mul(time,width),v.limit)),first.y};
        draw::op08(writer,marker,{add(marker.x,4.f),add(first.y,height)},0xffe5f2f1,0,0);
    }
    if(add(time,age)>v.limit){
        if(control&&ui::interaction::combined_key(a.keys,get<std::int16_t>(o.values.data(),0x2a6150-0x2a60e0))&&!a.flags.fire_latched){a.flags.fire_suppressed=1;a.flags.fire_latched=1;}
        s.expired=1;
    }
}
}
