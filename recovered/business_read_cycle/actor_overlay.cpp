#include "actor_overlay.hpp"
#include "../remaining_task_stages/rotation_math.hpp"
#include "../graphics_math/trig.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T get(const Actor& a,std::size_t o){return business::field<T>(a,o);}
bool byte(const Actor& a,std::size_t o){return get<std::uint8_t>(a,o)!=0;}
template<class T>T option(const config::Storage& s,std::size_t rva){T v;std::memcpy(&v,s.values.data()+rva-0x2a60e0,sizeof(v));return v;}
bool enabled(const config::Storage& s,std::size_t rva){return option<std::uint8_t>(s,rva)!=0;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float neg(float x){return std::bit_cast<float>(std::bit_cast<std::uint32_t>(x)^0x80000000u);}
float stroke(float size,float scale){const auto s=mul(size,.015f);return mul(1.43f>s?1.43f:_mm_cvtss_f32(_mm_min_ss(_mm_set_ss(3.3f),_mm_set_ss(s))),scale);}
void visit(void* c,Actor& a){draw_actor_overlay(a,*static_cast<ActorOverlayContext*>(c));}
}
void draw_actor_overlay(Actor& a,ActorOverlayContext& c){
    auto& d=c.drawing;auto& common=d.common;auto& w=common.writer;auto& p=c.parameters;const auto& options=common.options;
    if(!byte(a,0x89)||(byte(a,0x8d)&&!d.actors.force)||byte(a,0x8e))return;
    const auto y=sub(common.selected.position[1],get<float>(a,0x36c)),x=sub(common.selected.position[0],get<float>(a,0x368));
    common.state.distance=_mm_cvttss_si32(_mm_set_ss(div(root(add(mul(x,x),mul(y,y))),100.f)));
    if(common.state.distance>option<std::int16_t>(options,0x2a61c0))return;
    if(!byte(a,0x254)){
        if(&a==d.aim.target&&enabled(options,0x2a60f0)&&d.object.previous_config[0])p.visible=p.downed_visible=0;
        const auto size=get<float>(a,0x250);const bool suppressed=byte(a,0x1b)&&enabled(options,0x2a61f0);
        bool box=enabled(options,0x2a61da)&&!suppressed;
        if((enabled(options,0x2a61d8)||enabled(options,0x2a61d9))&&!suppressed){
            // Original small-size branch goes directly to the box even when
            // the explicit box option is disabled; unordered takes skeleton.
            if(6.f>mul(size,1.8f))box=true;
            else{
                const auto visible=byte(a,0x9c)?p.downed_visible:p.visible,occluded=byte(a,0x9c)?p.downed_occluded:p.occluded;
                ActorSkeletonContext s{options,d.visibility,w};
                draw_actor_skeleton(a,byte(a,0x1ac),visible,occluded,enabled(options,0x2a62c5)?0:visible,enabled(options,0x2a62c6)?0:occluded,stroke(size,p.stroke_scale),s);
            }
        }
        if(box){
            const auto width=mul(size,.85f),height=mul(sub(get<float>(a,0x378),get<float>(a,0x698)),1.1f);
            const auto top=sub(get<float>(a,0x378),height),left=sub(get<float>(a,0x374),mul(width,.5f));
            const bool visible=byte(a,0x69d)||byte(a,0x898);const auto color=byte(a,0x9c)?(visible?p.downed_visible:p.downed_occluded):(visible?p.visible:p.occluded);
            if(color)draw::op07(w,{left,top},{add(left,width),add(height,top)},color,0.f,0,stroke(size,p.stroke_scale));
        }
        if(!byte(a,0x260))return;
        if(enabled(options,0x2a61d4)){
            const auto width=add(mul(size,.85f),.2f),height=mul(sub(get<float>(a,0x378),get<float>(a,0x698)),1.1f);
            const auto left=sub(get<float>(a,0x374),mul(width,.5f));
            const auto bottom=add(sub(get<float>(a,0x378),height),height);const draw::Point r{add(width,left),bottom},l{add(left,0.f),bottom};
            const auto color=(d.draw_ticks/d.clock_divisor)%600<300?0xff4513d7u:0xff3f951du;const auto line=stroke(size,p.stroke_scale);
            draw::op02(w,r,{sub(r.x,mul(width,.25f)),add(bottom,0.f)},color,line);
            const auto up=mul(neg(height),.25f);draw::op02(w,r,{add(r.x,0.f),add(r.y,up)},color,line);
            draw::op02(w,l,{add(mul(width,.25f),l.x),add(l.y,0.f)},color,line);
            draw::op02(w,l,{add(l.x,0.f),add(l.y,up)},color,line);
        }
    }
    if(!byte(a,0x260))return;
    if(enabled(options,0x2a61d5)){
        const auto radius=mul(common.metrics.half_height,.4f);float lateral,vertical;bool inside=false;
        if(byte(a,0x255)){
            BodyVector camera;std::memcpy(camera.data(),common.camera.position.data(),12);
            const auto dx=sub(get<float>(a,0x368),camera[0]),dy=sub(get<float>(a,0x36c),camera[1]),dz=sub(get<float>(a,0x370),camera[2]);
            const auto& right=d.visibility.derived.basis[0];const auto& up=d.visibility.derived.basis[1];
            lateral=add(add(mul(dy,right[1]),mul(dx,right[0])),mul(dz,right[2]));
            vertical=neg(add(add(mul(dy,up[1]),mul(dx,up[0])),mul(dz,up[2])));
        }else{
            const auto head=get<draw::Point>(a,0x694);vertical=sub(head.y,common.metrics.half_height);lateral=sub(head.x,common.metrics.half_width);
            const auto dx=sub(d.center_x,head.x),dy=sub(d.center_y,head.y);inside=radius>=root(add(mul(dx,dx),mul(dy,dy)));
        }
        const auto angle=remaining_task_stages::rotation_math::arctangent2(lateral,vertical);constexpr auto pi=std::bit_cast<float>(0x40490fdbu);
        auto rotation=sub(pi,angle);if(inside)rotation=add(rotation,pi);
        const draw::Point center{add(mul(graphics_math::sine(angle),radius),d.center_x),add(mul(graphics_math::cosine(angle),radius),d.center_y)};
        draw::op0e(w,(byte(a,0x69d)?0x51617f34u:0u)+0xc167d40eu,center,{0.f,p.arrow_size},{std::bit_cast<float>(0x7f7fffffu),p.arrow_size},0xffe5f2f1u,0,rotation);
    }
    if(enabled(options,0x2a61d2)&&byte(a,0x69c))draw::op02(w,get<draw::Point>(a,0x694),{d.center_x,d.center_y},(byte(a,0x69d)?0xffb668feu:0u)+0xffe5f2f1u,mul(common.metrics.height_scale,1.2f));
}
ActorOverlayRoute draw_actor_overlays(ActorOverlayContext& c,business::ActorTable& actors,const std::uint8_t& suppress){
    if(c.drawing.common.frame.entity.immediate)return ActorOverlayRoute::immediate;
    if(suppress)return ActorOverlayRoute::suppressed;
    business::visit(actors,{&c,visit});return ActorOverlayRoute::warnings;
}
}
