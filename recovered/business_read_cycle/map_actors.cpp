#include "map_actors.hpp"
#include "map_landmarks.hpp"
#include <bit>
#include <smmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float ceil(float a){return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(a),10));}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
float f(std::uint32_t a){return std::bit_cast<float>(a);}
float neg(float a){return f(std::bit_cast<std::uint32_t>(a)^0x80000000u);}
float absolute(float a){return f(std::bit_cast<std::uint32_t>(a)&0x7fffffffu);}
template<class T>T get(const Actor& a,std::size_t o){return business::field<T>(a,o);}
bool byte(const Actor& a,std::size_t o){return get<std::uint8_t>(a,o)!=0;}
bool enabled(const config::Storage& c,std::size_t r){return c.values[r-0x2a60e0]!=0;}
draw::Point bounded_position(const Actor& a,const frame_reads::World& w,const BoundedMap& m){return {add(div(sub(add(integer(w.index_a),get<float>(a,0x368)),m.world_origin.x),m.world_per_pixel.x),m.position.x),add(div(sub(add(integer(w.index_b),get<float>(a,0x36c)),m.world_origin.y),m.world_per_pixel.y),m.position.y)};}
draw::Point whole_position(const Actor& a,const frame_reads::World& w,const WholeMap& m){return {add(div(add(integer(w.index_a),get<float>(a,0x368)),m.world_per_pixel.x),m.position.x),add(div(add(integer(w.index_b),get<float>(a,0x36c)),m.world_per_pixel.y),m.position.y)};}
bool bounded_visible(const draw::Point& p,const BoundedMap& m){return !(m.position.x>p.x)&&!(m.position.y>p.y)&&!(p.x>add(m.size.x,m.position.x))&&!(p.y>add(m.size.y,m.position.y));}
void arrow(const Actor& a,draw::Writer& w,draw::Point center,float length,float thickness,bool whole_normal,bool dot){
    const auto x=get<float>(a,0x248),y=get<float>(a,0x24c);const auto side=ceil(div(thickness,3.f));
    const auto sx=mul(whole_normal?mul(y,side):mul(side,y),.5f),sy=mul(mul(neg(x),side),.5f);
    const draw::Point end{add(whole_normal?mul(x,length):mul(length,x),center.x),add(whole_normal?mul(y,length):mul(length,y),center.y)};
    // The dot path reverses ADDSS operands at the near and far corners.
    const draw::Point p0{dot?add(sx,center.x):add(center.x,sx),dot?add(sy,center.y):add(center.y,sy)};
    const draw::Point p1{dot?add(sx,end.x):add(end.x,sx),dot?add(sy,end.y):add(end.y,sy)};
    draw::op06(w,p0,p1,{sub(end.x,sx),sub(end.y,sy)},{sub(center.x,sx),sub(center.y,sy)},0xffe5f2f1u);
}
void symbol(Actor& a,MapActorContext& context,bool whole){
    auto& d=context.drawing;auto& p=d.common.bones.projected;auto& w=d.common.writer;const auto& s=context.state;
    if(!byte(a,0x1b)){
        const auto height=whole?s.whole_line:s.bounded_line;const auto offset=mul(height,f(0x3ed70a3du)),radius=mul(height,f(0x3f4f5c29u));
        p.x=ceil(p.x);const auto x=add(p.x,0.f);p.y=sub(ceil(p.y),offset);const draw::Point center{x,add(p.y,offset)};
        if(!byte(a,0x9c)){const auto thickness=mul(radius,f(0x3f266666u));arrow(a,w,center,mul(thickness,f(0x40733333u)),thickness,whole,false);}
        const auto color=web_radar_producer::actor_color(d.radar,a);draw::op13(w,center,radius,static_cast<std::uint32_t>(color>>32),static_cast<std::uint32_t>(color),radius);
    }else{
        auto radius=mul(ceil(mul(byte(a,0x1c)?5.f:4.375f,d.common.metrics.ui_scale)),minimum(root(whole?s.whole.scale:s.bounded.scale),2.f));
        if(whole)radius=mul(radius,f(0x3f333333u));
        if(!byte(a,0x9c))arrow(a,w,p,mul(radius,f(0x40733333u)),radius,false,true);
        draw::op0a(w,p,add(radius,1.f),0xff222222u,0);draw::op0a(w,p,radius,0xff3f951du,0);
    }
}
bool active(const Actor& a,const ActorDrawContext& d){return byte(a,0x89)&&(!byte(a,0x8d)||d.actors.force)&&!byte(a,0x8e);}
std::uint32_t flashing(const ActorDrawContext& d){return (d.draw_ticks/d.clock_divisor)%400<200?0xff4513d7u:0xff3f951du;}
}
bool clip_map_segment(draw::Point& first,draw::Point& second,const draw::Point& origin,const draw::Point& size){
    const auto dx=sub(second.x,first.x),dy=sub(second.y,first.y);const std::array<float,4> p{neg(dx),dx,neg(dy),dy};
    const std::array<float,4> q{sub(first.x,origin.x),sub(add(origin.x,size.x),first.x),sub(first.y,origin.y),sub(add(origin.y,size.y),first.y)};
    float low=0.f,high=1.f;
    for(unsigned i=0;i<4;++i){
        if(std::bit_cast<double>(std::uint64_t{0x3eb0c6f7a0b5ed8d})>static_cast<double>(absolute(p[i]))){if(0.f>q[i])return false;}
        else{const auto t=div(q[i],p[i]);if(0.f>p[i])low=maximum(t,low);else high=minimum(t,high);}
    }
    if(low>high)return false;
    const draw::Point a{add(mul(dx,low),first.x),add(mul(dy,low),first.y)},b{add(mul(dx,high),first.x),add(mul(dy,high),first.y)};first=a;second=b;return true;
}
bool map_contains(const draw::Point& p,const draw::Point& origin,const draw::Point& size){return p.x>=origin.x&&add(origin.x,size.x)>=p.x&&p.y>=origin.y&&add(origin.y,size.y)>=p.y;}
const MapLandmark* map_landmarks(std::int32_t kind,std::uint8_t& count){
    switch(kind){case 4:count=15;return map_data::kind4.data();case 6:count=15;return map_data::kind6.data();case 7:count=8;return map_data::kind7.data();case 8:count=10;return map_data::kind8.data();case 13:count=15;return map_data::kind13.data();case 14:count=35;return map_data::kind14.data();case 15:count=15;return map_data::kind15.data();default:return nullptr;}
}
void draw_bounded_dormant_actor(Actor& a,MapActorContext& c){if(!byte(a,0x8b))return;auto& d=c.drawing;auto& p=d.common.bones.projected;p=bounded_position(a,d.common.frame.world,c.state.bounded);if(bounded_visible(p,c.state.bounded))draw::op0e(d.common.writer,0x27a24f24u,p,{0.f,c.state.dormant_size.x},{f(0x7f7fffffu),c.state.dormant_size.x},0xffe5f2f1u,0,0.f);}
void draw_whole_dormant_actor(Actor& a,MapActorContext& c){if(!byte(a,0x8b))return;auto& d=c.drawing;auto& p=d.common.bones.projected;p=whole_position(a,d.common.frame.world,c.state.whole);draw::op0e(d.common.writer,0x27a24f24u,p,{0.f,c.state.dormant_size.y},{f(0x7f7fffffu),c.state.dormant_size.y},0xffe5f2f1u,0,0.f);}
void draw_bounded_actor(Actor& a,MapActorContext& c){
    auto& d=c.drawing;if(!active(a,d))return;auto& p=d.common.bones.projected;const auto& m=c.state.bounded;p=bounded_position(a,d.common.frame.world,m);
    if(enabled(d.common.options,0x2a61d3)&&byte(a,0x260)){
        const auto dx=sub(p.x,m.selected.x),dy=sub(p.y,m.selected.y);draw::Point endpoint=p;
        if(m.position.x>p.x){endpoint.x=m.position.x;endpoint.y=add(mul(div(sub(m.position.x,m.selected.x),dx),dy),m.selected.y);}
        else{const auto right=add(m.size.x,m.position.x);if(p.x>right){endpoint.x=right;endpoint.y=add(mul(div(sub(right,m.selected.x),dx),dy),m.selected.y);}}
        if(m.position.y>endpoint.y){endpoint.y=m.position.y;endpoint.x=add(mul(div(sub(m.position.y,m.selected.y),dy),dx),m.selected.x);}
        else{const auto bottom=add(m.size.y,m.position.y);if(endpoint.y>bottom){endpoint.y=bottom;endpoint.x=add(mul(div(sub(bottom,m.selected.y),dy),dx),m.selected.x);}}
        draw::op02(d.common.writer,m.selected,endpoint,flashing(d),2.f);
    }
    if(bounded_visible(p,m))symbol(a,c,false);
}
void draw_whole_actor(Actor& a,MapActorContext& c){auto& d=c.drawing;if(!active(a,d))return;auto& p=d.common.bones.projected;p=whole_position(a,d.common.frame.world,c.state.whole);if(enabled(d.common.options,0x2a61d3)&&byte(a,0x260))draw::op02(d.common.writer,c.state.whole.selected,p,flashing(d),2.f);symbol(a,c,true);}
}
