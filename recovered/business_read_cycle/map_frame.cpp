#include "map_frame.hpp"
#include "map_extra_data.hpp"
#include "../graphics_math/trig.hpp"
#include <bit>
#include <smmintrin.h>
namespace neptune::business_read_cycle {
namespace {
using draw::Point;
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float ceil(float a){return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(a),10));}
float floor(float a){return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(a),9));}
float nearest(float a){return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(a),8));}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
float unsigned_integer(std::uint32_t a){return _mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),a));}
float neg(float a){return f(std::bit_cast<std::uint32_t>(a)^0x80000000u);}
template<class T>T at(const void* p,std::size_t off){T v;std::memcpy(&v,static_cast<const std::uint8_t*>(p)+off,sizeof(v));return v;}
template<class T>T option(const config::Storage& s,std::uint32_t r){return at<T>(s.values.data(),r-0x2a60e0);}
bool enabled(const config::Storage& s,std::uint32_t r){return option<std::uint8_t>(s,r)!=0;}
template<class T>T shared(const position_sharing::State& s,std::uint32_t r){return at<T>(&s,r-0x296840);}
std::uint32_t color(std::uint16_t v){return 0xff000000u|((v&31u)*255u/31u<<16)|(((v>>5)&63u)*255u/63u<<8)|((v>>11)&31u)*255u/31u;}
Point bounded_point(Point p,const BoundedMap& m){return {add(div(sub(p.x,m.world_origin.x),m.world_per_pixel.x),m.position.x),add(div(sub(p.y,m.world_origin.y),m.world_per_pixel.y),m.position.y)};}
Point whole_point(Point p,const WholeMap& m){return {add(div(p.x,m.world_per_pixel.x),m.position.x),add(div(p.y,m.world_per_pixel.y),m.position.y)};}
// Original inline secondary/peer bounds use JA, unlike ordered 74A18.
bool inside_unordered(Point p,const BoundedMap& m){return !(m.position.x>p.x)&&!(m.position.y>p.y)&&!(p.x>add(m.position.x,m.size.x))&&!(p.y>add(m.position.y,m.size.y));}
bool inside_secondary(Point p,const BoundedMap& m){return p.x>=m.position.x&&p.y>=m.position.y&&add(m.position.x,m.size.x)>=p.x&&add(m.position.y,m.size.y)>=p.y;}
void icon(draw::Writer& w,std::uint32_t id,Point p,float size,std::uint32_t rgba=0xffe5f2f1u,float angle=0.f){draw::op0e(w,id,p,{0.f,size},{f(0x7f7fffffu),size},rgba,0,angle);}
void strip(draw::Writer& w,Point a,Point b,float sx,float sy,bool reverse_near=false,bool reverse_far=false){
    draw::op06(w,{reverse_near?add(a.x,sx):add(sx,a.x),reverse_near?add(a.y,sy):add(sy,a.y)},
        {reverse_far?add(b.x,sx):add(sx,b.x),reverse_far?add(b.y,sy):add(sy,b.y)},
        {sub(b.x,sx),sub(b.y,sy)},{sub(a.x,sx),sub(a.y,sy)},0xffe5f2f1u);
}
void map_parameters(MapActorContext& c){
    const auto& m=c.drawing.common.metrics;const auto& o=c.drawing.common.options;auto& s=c.state;
    const auto large=mul(m.height_scale,34.f),small=mul(m.height_scale,18.f),denominator=m.font_sizes[1];
    const auto px=integer(option<std::int16_t>(o,0x2a6236)),py=integer(option<std::int16_t>(o,0x2a6238));
    const auto sx=integer(option<std::int16_t>(o,0x2a6248)),sy=integer(option<std::int16_t>(o,0x2a624a));
    s.primary_size={div(mul(px,large),100.f),div(mul(py,large),100.f)};
    s.secondary_size={div(mul(sx,large),100.f),div(mul(sy,large),100.f)};
    s.bounded_font=integer(option<std::int16_t>(o,0x2a620c));s.bounded_line=div(mul(s.bounded_font,m.line_heights[1]),denominator);
    s.whole_font=integer(option<std::int16_t>(o,0x2a620e));s.whole_line=div(mul(s.whole_font,m.line_heights[1]),denominator);
    s.base_small=small;s.base_large=large;s.secondary_inner={div(mul(sx,small),100.f),div(mul(sy,small),100.f)};
    s.dormant_size={large,large};s.primary_inner={div(mul(px,denominator),100.f),div(mul(py,denominator),100.f)};
}
void bounded_layout(MapFrameContext& c){
    auto& d=c.actors.drawing;const auto& metrics=d.common.metrics;const auto& fup=c.followup;auto& m=c.actors.state.bounded;
    const auto scalar=f(fup.status_scalar),half=mul(scalar,.5f),aspect=c.render.aspect_scale;
    const auto height=floor(mul(d.common.frame.status.scalar?461.f:261.f,metrics.height_scale));
    m.size={div(height,aspect),height};
    const auto world_scale=div(d.common.frame.status.scalar?70651.f:40000.f,scalar);
    const auto position=Point{nearest(sub(sub(metrics.width,div(mul(metrics.height_scale,32.f),aspect)),m.size.x)),nearest(sub(sub(metrics.height, mul(metrics.height_scale,29.f)),height))};
    const auto ratio=Point{div(scalar,m.size.x),div(scalar,height)};
    const auto& world=*c.worlds.first;const auto extent=unsigned_integer(at<std::uint32_t>(&world,8));
    const bool mod=std::strcmp(reinterpret_cast<const char*>(world.secondary_name),"MOD_Main")==0;
    const auto x=f(fup.status_position[0]),y=f(fup.status_position[1]);
    if(mod){
        const auto upper_x=sub(extent,11500.f),upper_y=sub(extent,5500.f);
        m.world_origin.x=sub(half,11500.f)>x?-11500.f:x>sub(upper_x,half)?sub(upper_x,scalar):sub(x,half);
        m.world_origin.y=sub(half,5500.f)>y?-5500.f:y>sub(upper_y,half)?sub(upper_y,scalar):sub(y,half);
    }else{
        m.world_origin.x=half>x?0.f:x>sub(extent,half)?sub(extent,scalar):sub(x,half);
        m.world_origin.y=half>y?0.f:y>sub(extent,half)?sub(extent,scalar):sub(y,half);
    }
    m.scale=world_scale;m.position=position;m.world_per_pixel=ratio;
    const auto& w=d.common.frame.world;const auto& p=d.common.selected.position;
    m.selected=bounded_point({add(integer(w.index_a),p[0]),add(integer(w.index_b),p[1])},m);
}
void selected_line(MapFrameContext& c,bool whole,Point clipping_origin={},Point clipping_size={}){
    auto& d=c.actors.drawing;auto& s=c.actors.state;const auto& a=*d.common.frame.selection.actor;
    const auto x=business::field<float>(a,0x248),y=business::field<float>(a,0x24c),aspect=c.render.aspect_scale;
    auto start=whole?s.whole.selected:s.bounded.selected;Point end;
    const auto width=mul(d.common.metrics.ui_scale,1.25f);float sx,sy;
    if(whole){const auto length=div(100000.f,s.whole.world_per_pixel.y);end={add(div(mul(length,x),aspect),start.x),add(mul(length,y),start.y)};sx=mul(div(y,aspect),mul(width,.5f));sy=mul(neg(x),mul(width,.5f));}
    else{end={add(div(mul(x,10000.f),aspect),start.x),add(mul(y,10000.f),start.y)};clipping_origin=s.bounded.position;clipping_size=s.bounded.size;sx=mul(mul(width,.5f),y);sy=mul(neg(x),mul(width,.5f));}
    if(clip_map_segment(start,end,clipping_origin,clipping_size))strip(d.common.writer,start,end,sx,sy);
}
void landmarks(MapFrameContext& c,bool whole){
    auto& d=c.actors.drawing;auto& s=c.actors.state;const auto& options=d.common.options;const auto category=at<std::uint32_t>(c.worlds.first,12);
    if(enabled(options,whole?0x2a6259:0x2a6258)){
        std::uint8_t count=0;const auto* data=map_landmarks(static_cast<std::int32_t>(category),count);
        if(data)for(unsigned i=0;i<count;++i){const auto p=whole?whole_point({data[i][0],data[i][1]},s.whole):bounded_point({data[i][0],data[i][1]},s.bounded);if(whole||map_contains(p,s.bounded.position,s.bounded.size))icon(d.common.writer,0x141b92d6u,p,s.base_small);}
    }
    if(enabled(options,whole?0x2a625b:0x2a625a)&&category==4){for(const auto& a:map_data::special){const auto p=whole?whole_point({a[0],a[1]},s.whole):bounded_point({a[0],a[1]},s.bounded);if(whole||map_contains(p,s.bounded.position,s.bounded.size))icon(d.common.writer,0x5a81a09eu,p,mul(s.base_small,f(0x3fa66666u)),0xff00e6feu);}}
}
void secondary_objects(MapFrameContext& c,bool whole,bool dormant){
    auto& d=c.actors.drawing;auto& fstate=d.common.frame;auto& s=c.actors.state;const auto& world=fstate.world;
    for(std::int32_t i=0;i<fstate.secondary_count;++i){
        const auto& a=*fstate.secondary[i];const auto kind=frame_reads::load<std::uint8_t>(a,0xc);const auto x=integer(world.index_a),y=integer(world.index_b);
        volatile float relative_y=sub(frame_reads::load<float>(a,0x54),y);
        volatile float relative_x=dormant&&!whole?0.f:sub(frame_reads::load<float>(a,0x50),x);
        if(dormant?kind!=25:kind!=26&&static_cast<std::uint8_t>(kind-27)>1)continue;
        const Point position{add(dormant&&!whole?sub(frame_reads::load<float>(a,0x50),x):relative_x,x),add(relative_y,y)};
        auto& p=d.common.bones.projected;p=whole?whole_point(position,s.whole):bounded_point(position,s.bounded);
        if(whole||(dormant?inside_unordered(p,s.bounded):inside_secondary(p,s.bounded)))icon(d.common.writer,dormant?0x27a24f24u:0xbee67dc8u,p,dormant?(whole?s.dormant_size.y:s.dormant_size.x):(whole?s.secondary_inner.y:s.secondary_inner.x));
    }
}
void containers(MapFrameContext& c,bool whole){
    auto& d=c.actors.drawing;auto& frame=d.common.frame;auto& s=c.actors.state;
    for(std::int32_t i=0;i<frame.primary_count;++i){const auto& a=*frame.primary[i];const auto kind=frame_reads::load<std::uint8_t>(a,0x14);if(kind!=30&&kind!=31)continue;
        const Point p0{frame_reads::load<float>(a,0x28),frame_reads::load<float>(a,0x2c)};const auto p=whole?whole_point(p0,s.whole):bounded_point(p0,s.bounded);
        if(whole||map_contains(p,s.bounded.position,s.bounded.size))icon(d.common.writer,kind==30?0xb3eeb7f8u:0x476e3d60u,p,kind==30?(whole?s.secondary_size.y:s.secondary_size.x):(whole?s.secondary_inner.y:s.secondary_inner.x));
    }
}
void primary_objects(MapFrameContext& c,bool whole){
    auto& d=c.actors.drawing;auto& common=d.common;auto& frame=common.frame;auto& s=c.actors.state;const auto& o=common.options;
    for(std::int32_t i=0;i<frame.primary_count;++i){
        const auto& a=*frame.primary[i];const auto kind=frame_reads::load<std::uint8_t>(a,0x14);const auto mode=frame_reads::load<std::uint32_t>(a,0x10);
        std::uint32_t id,rgba;float angle=0.f;
        if((kind==32||kind==33)&&(!common.hotkeys.battle_mode||enabled(o,whole?0x2a61be:0x2a61bb))){id=mode-9u<=2?0x694bc7afu:0x6f420eebu;rgba=common.display.colors[6];}
        else if(kind==34&&(!common.hotkeys.battle_mode||enabled(o,whole?0x2a61bf:0x2a61bc))){id=0x6f420eebu;rgba=common.display.colors[7];}
        else if(kind==36){id=0xa7e494c9u;rgba=common.display.colors[6];angle=add(mul(frame_reads::load<float>(a,0x5c),f(0x3c8efa35u)),f(0x3fc90fdbu));}
        else continue;
        const Point original{frame_reads::load<float>(a,0x28),frame_reads::load<float>(a,0x2c)};
        const auto p=whole?whole_point(original,s.whole):bounded_point(original,s.bounded);
        if(!whole&&!map_contains(p,s.bounded.position,s.bounded.size))continue;
        const auto y=sub(common.selected.world_position[1],original.y),x=sub(common.selected.world_position[0],original.x);
        if(root(add(mul(x,x),mul(y,y)))>1000.f)icon(common.writer,id,p,whole?s.primary_size.y:s.primary_size.x,rgba,angle);
        if(enabled(o,whole?0x2a6231:0x2a6230)){
            const auto* entry=object_catalog::lookup(common.catalog,frame_reads::load<std::uint32_t>(a,8),common.remote,common.memory);
            draw::formatted_text(common.writer,{p.x,add(mul(whole?s.primary_size.y:s.primary_size.x,.25f),p.y)},rgba,0xff222222u,0,whole?s.primary_inner.y:s.primary_inner.x,0x1200,entry->name,nullptr);
        }
    }
}
void bounded_dormant(void* p,Actor& a){draw_bounded_dormant_actor(a,*static_cast<MapActorContext*>(p));}
void whole_dormant(void* p,Actor& a){draw_whole_dormant_actor(a,*static_cast<MapActorContext*>(p));}
void bounded_active(void* p,Actor& a){draw_bounded_actor(a,*static_cast<MapActorContext*>(p));}
void whole_active(void* p,Actor& a){draw_whole_actor(a,*static_cast<MapActorContext*>(p));}
void peers(MapFrameContext& c,bool whole){
    auto& d=c.actors.drawing;auto& s=c.actors.state;auto& radar=d.radar;const auto& sharing=radar.sharing;
    if(!sharing.config.effective_share_enabled&&!d.common.frame.selection.blocked)return;
    for(std::int32_t i=0;i<radar.peers.count;++i){
        const auto& peer=radar.peers.points[i];auto p=whole?whole_point({peer.x,peer.y},s.whole):bounded_point({peer.x,peer.y},s.bounded);
        if(!whole&&!inside_unordered(p,s.bounded))continue;
        const auto offset=static_cast<std::uint32_t>((static_cast<std::int64_t>(c.post_primary.buffer)*110+peer.index)*44);
        const auto angle=add(mul(mul(integer(shared<std::uint16_t>(sharing,0x29bee8+peer.index*16)),f(0x3bb400b4u)),f(0x3c8efa35u)),f(0x3fc90fdbu));
        const auto x=graphics_math::cosine(angle),y=graphics_math::sine(angle);
        const bool down=shared<std::uint8_t>(sharing,0x299937+offset)!=0;
        const bool team_icon=!down&&(whole?sharing.config.bigmap_team_icon:sharing.config.minimap_team_icon);
        float radius,offset_y=0.f;Point center=p;
        if(team_icon){
            const auto height=mul(div(integer(static_cast<std::int16_t>(whole?sharing.config.bigmap_icon_size:sharing.config.minimap_icon_size)),100.f),whole?s.whole_line:s.bounded_line);
            radius=mul(height,f(0x3f4f5c29u));offset_y=mul(height,f(0x3ed70a3du));p={ceil(p.x),sub(ceil(p.y),offset_y)};
            center={add(p.x,0.f),whole?add(offset_y,p.y):add(p.y,offset_y)};
        }else{
            radius=mul(ceil(div(mul(mul(d.common.metrics.ui_scale,down?4.375f:5.75f),integer(static_cast<std::int16_t>(sharing.config.dot_size))),100.f)),minimum(root(whole?s.whole.scale:s.bounded.scale),2.f));
            if(whole&&!down)radius=mul(radius,f(0x3f333333u));
        }
        const auto thickness=team_icon?mul(radius,f(0x3f266666u)):radius,side=ceil(div(thickness,3.f)),length=mul(thickness,f(0x40733333u));
        const Point end{add(team_icon&&!whole?mul(length,x):mul(x,length),center.x),add(team_icon&&!whole?mul(length,y):mul(y,length),center.y)};
        const auto sx=mul(mul(y,side),.5f),sy=mul(mul(neg(x),side),.5f);
        if(team_icon){
            const Point near_point{whole?add(center.x,sx):add(sx,center.x),add(sy,center.y)},far_point{add(sx,end.x),add(sy,end.y)};
            draw::op06(d.common.writer,near_point,far_point,{sub(end.x,sx),sub(end.y,sy)},{sub(center.x,sx),sub(center.y,sy)},0xffe5f2f1u);
            auto team=static_cast<std::int32_t>(shared<std::uint8_t>(sharing,0x299914+offset));const auto mapped=web_radar_producer::mapped_team(radar,team);if(mapped>0)team=mapped;
            const auto rgba=web_radar_producer::palette_color(team);
            draw::op13(d.common.writer,{add(p.x,0.f),whole?add(offset_y,p.y):add(p.y,offset_y)},radius,rgba,team,radius);
        }else{
            const Point near_point{add(center.x,sx),down?add(center.y,sy):add(sy,center.y)},far_point{down?add(end.x,sx):add(sx,end.x),down?add(end.y,sy):add(sy,end.y)};
            draw::op06(d.common.writer,near_point,far_point,{sub(end.x,sx),sub(end.y,sy)},{sub(center.x,sx),sub(center.y,sy)},0xffe5f2f1u);
            draw::op0a(d.common.writer,p,add(radius,1.f),0xff222222u,0);draw::op0a(d.common.writer,p,radius,down?0xff3f951du:color(sharing.config.dot_color),0);
        }
    }
}
void object_layers(MapFrameContext& c,bool whole){
    auto& d=c.actors.drawing;auto& options=d.common.options;
    landmarks(c,whole);
    if(enabled(options,whole?0x2a6247:0x2a6246)&&(whole||!d.common.hotkeys.battle_mode||enabled(options,0x2a61bd))){secondary_objects(c,whole,false);containers(c,whole);}
    if(enabled(options,whole?0x2a622f:0x2a622e))primary_objects(c,whole);
    if(enabled(options,whole?0x2a6257:0x2a6256)){business::visit(d.radar.actors,{&c.actors,whole?whole_dormant:bounded_dormant});secondary_objects(c,whole,true);}
    business::visit(d.radar.actors,{&c.actors,whole?whole_active:bounded_active});peers(c,whole);
}
void whole_layout(MapFrameContext& c,Point& clip_origin,Point& clip_size){
    auto& d=c.actors.drawing;const auto& metrics=d.common.metrics;auto& m=c.actors.state.whole;const auto* data=c.followup.entity_data.data();const auto aspect=c.render.aspect_scale;
    const bool mod=std::strcmp(reinterpret_cast<const char*>(c.worlds.first->secondary_name),"MOD_Main")==0;
    const auto scale=div(at<float>(data,8),1080.f);m.scale=scale;const auto size=mul(scale,metrics.height);
    m.position.x=sub(metrics.half_width,div(add(mul(sub(sub(at<float>(data,32),.5f),div(at<float>(data,0),at<float>(data,8))),size),mul(mod?metrics.half_width:metrics.half_height,scale)),aspect));
    m.position.y=sub(metrics.half_height,add(mul(sub(sub(at<float>(data,36),.5f),div(at<float>(data,4),at<float>(data,12))),size),mul(scale,metrics.half_height)));
    clip_size={mod?metrics.width:div(mul(mul(metrics.half_height,2.f),scale),aspect),metrics.height};clip_origin={sub(metrics.half_width,mul(clip_size.x,.5f)),0.f};
    m.world_per_pixel.y=div(unsigned_integer(at<std::uint32_t>(c.worlds.first,8)),size);m.world_per_pixel.x=mul(m.world_per_pixel.y,aspect);
    if(mod){m.position.x=add(div(50390.f,m.world_per_pixel.x),m.position.x);m.position.y=add(div(5500.f,m.world_per_pixel.y),m.position.y);}
    const auto& w=d.common.frame.world;const auto& p=d.common.selected.position;m.selected=whole_point({add(integer(w.index_a),p[0]),add(integer(w.index_b),p[1])},m);
}
void markers(MapFrameContext& c){
    auto& d=c.actors.drawing;const auto scale=div(d.common.metrics.height,1440.f);
    for(unsigned i=0;i<4;++i){const auto* data=d.common.frame.chains.result.data()+i*12;if(!at<std::uint64_t>(data,0)&&!at<std::uint32_t>(data,8))continue;
        const auto size=mul(mul(scale,12.f),f(0x40233333u));const auto p=whole_point({at<float>(data,0),at<float>(data,4)},c.actors.state.whole);
        icon(d.common.writer,map_data::marker_icons[i+(scale>1.f?4:0)],{sub(p.x,0.f),sub(p.y,mul(size,.5f))},size);
    }
}
}
MapFrameRoute draw_map_frame(MapFrameContext& c){
    map_parameters(c.actors);auto& d=c.actors.drawing;const auto& fstate=d.common.frame;
    if(fstate.entity.disabled&&!fstate.chains.blocked){bounded_layout(c);if(enabled(d.common.options,0x2a6210))selected_line(c,false);object_layers(c,false);}
    if(!fstate.entity.immediate||fstate.chains.blocked)return MapFrameRoute::final_selection;
    Point origin,size;whole_layout(c,origin,size);if(enabled(d.common.options,0x2a6211))selected_line(c,true,origin,size);object_layers(c,true);markers(c);return MapFrameRoute::frame_tail;
}
}
