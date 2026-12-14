#include "primary_draw.hpp"
#include "actor_projection.hpp"
#include "../graphics_math/trig.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <smmintrin.h>
namespace neptune::business_read_cycle {
namespace {
using Vector=std::array<float,3>;
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::int32_t x){return _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(x)));}
float uint_float(std::uint32_t x){return _mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),static_cast<std::int64_t>(x)));}
std::int32_t truncate(float x){return _mm_cvttss_si32(_mm_set_ss(x));}
std::int32_t ceil_integer(float x){return _mm_cvttss_si32(_mm_round_ps(_mm_set_ss(x),10));}
std::int32_t increment(std::int32_t x){return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(x)+1);}
double dadd(double a,double b){return _mm_cvtsd_f64(_mm_add_sd(_mm_set_sd(a),_mm_set_sd(b)));}
double dsub(double a,double b){return _mm_cvtsd_f64(_mm_sub_sd(_mm_set_sd(a),_mm_set_sd(b)));}
double dmul(double a,double b){return _mm_cvtsd_f64(_mm_mul_sd(_mm_set_sd(a),_mm_set_sd(b)));}
double ddiv(double a,double b){return _mm_cvtsd_f64(_mm_div_sd(_mm_set_sd(a),_mm_set_sd(b)));}
float single(double x){return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(),_mm_set_sd(x)));}
template<class T>T option(const config::Storage& o,std::uint32_t rva){T v;std::memcpy(&v,o.values.data()+rva-0x2a60e0,sizeof(v));return v;}
template<class T>T value(const object_names::Entry& e,std::size_t off){T v;std::memcpy(&v,reinterpret_cast<const std::uint8_t*>(&e)+off,sizeof(v));return v;}
std::uint32_t rgb565(std::uint16_t v){return 0xff000000u|((v&31u)*255u/31u<<16)|(((v>>5)&63u)*255u/63u<<8)|((v>>11)&31u)*255u/31u;}
Vector relative(const Vector& v,const frame_reads::World& w){return {sub(v[0],integer(std::bit_cast<std::int32_t>(w.index_a))),sub(v[1],integer(std::bit_cast<std::int32_t>(w.index_b))),v[2]};}
float along_xy(const Vector& point,const Vector& origin,const std::array<float,2>& direction){return add(mul(sub(point[0],origin[0]),direction[0]),mul(sub(point[1],origin[1]),direction[1]));}
float along_yx(const Vector& point,const Vector& origin,const std::array<float,2>& direction){return add(mul(sub(point[1],origin[1]),direction[1]),mul(sub(point[0],origin[0]),direction[0]));}
float radius(const object_names::Entry& entry){return mul(uint_float(value<std::uint32_t>(entry,16)),100.f);}
void label(ItemDrawContext& c,const object_names::Entry& item,std::uint32_t color,float size){
    const std::uint64_t args[]{reinterpret_cast<std::uintptr_t>(item.name),static_cast<std::uint32_t>(c.state.distance)};
    draw::formatted_text(c.writer,c.bones.projected,color,0xff222222,0,size,0x1200,u"[%s]%d",args);
}
void line(ItemDrawContext& c,const Vector& a,const Vector& b,std::uint32_t color){
    draw::Point first,second;
    if(project_segment(a.data(),b.data(),first,second,c.camera,c.projection,c.metrics))draw::op02(c.writer,first,second,color,mul(c.metrics.ui_scale,2.2f));
}
void horizontal_circle(ItemDrawContext& c,const Vector& point,const object_names::Entry& entry,std::uint32_t color){
    if(!(entry.reserved_06&2))return;
    if(!option<std::uint8_t>(c.options,value<std::uint32_t>(entry,16)<=10?0x2a6264:0x2a6265))return;
    const auto r=radius(entry);if(!(mul(r,4.f)>mul(integer(c.state.distance),100.f)))return;
    const auto size=point_screen_size(point.data(),r,c.camera,c.projection);
    const auto count=std::clamp(truncate(add(div(mul(maximum(1.f,size),f(0x40c90fdbu)),5.f),0.99900001f)),12,128);
    const auto step=div(f(0x40c90fdbu),integer(count));std::array<draw::Point,129> points;std::array<std::uint8_t,129> valid;
    for(std::int32_t i=0;i<count;++i){
        const auto angle=mul(integer(i),step);const Vector v{add(mul(graphics_math::cosine(angle),r),point[0]),add(mul(graphics_math::sine(angle),r),point[1]),point[2]};
        valid[i]=project_point(v.data(),points[i],c.camera,c.projection,c.metrics);
    }
    valid[count]=valid[0];points[count]=points[0];
    for(std::int32_t i=0;i<count;++i)if(valid[i]&&valid[i+1])draw::op02(c.writer,points[i],points[i+1],color,mul(c.metrics.ui_scale,2.2f));
}
void fit_trajectory(PrimaryDrawContext& context,Trajectory& t,const frame_reads::Primary& node,const object_names::Entry& item){
    auto& c=context.common;const float now=f(c.frame.world.fallback_count);t.attempts=increment(t.attempts);
    const auto first=t.next%30,last=(t.next+29)%30;const auto origin=t.history[first];
    const auto elapsed=sub(now,t.timestamps[first]),dx=sub(t.history[last][0],origin[0]),dy=sub(t.history[last][1],origin[1]);
    const auto xy=root(add(mul(dy,dy),mul(dx,dx)));auto z=sub(t.history[last][2],origin[2]);if(0.f>z)z=f(std::bit_cast<std::uint32_t>(z)^0x80000000u);
    // Original JB also takes the unordered branch.
    if(!(maximum(xy,z)>=mul(elapsed,1000.f))){t.reason=1;return;}
    const std::array<float,2> direction{div(dx,xy),div(dy,xy)};
    double xx=0,xxx=0,xxxx=0,zxx=0,zx=0;
    for(std::int32_t i=0;i<30;++i){const auto& p=t.history[(t.next+i)%30];const double x=along_yx(p,origin,direction),height=sub(p[2],origin[2]),square=dmul(x,x);
        xx=dadd(xx,square);xxx=dadd(xxx,dmul(square,x));xxxx=dadd(xxxx,dmul(square,square));zxx=dadd(zxx,dmul(height,square));zx=dadd(zx,dmul(height,x));
    }
    const auto determinant=dsub(dmul(xxxx,xx),dmul(xxx,xxx));if(!(determinant>1e-12)){t.reason=2;return;}
    const auto quadratic=ddiv(dsub(dmul(zxx,xx),dmul(zx,xxx)),determinant),linear=ddiv(dsub(dmul(zx,xxxx),dmul(zxx,xxx)),determinant);
    if(!(0.>quadratic)){t.reason=3;return;}
    double square_error=0;
    for(std::int32_t i=0;i<t.count;++i){const auto& p=t.history[(t.next-t.count+30+i)%30];const double x=along_yx(p,origin,direction),height=sub(p[2],origin[2]);
        const auto error=dsub(height,dadd(dmul(dmul(x,quadratic),x),dmul(x,linear)));square_error=dadd(square_error,dmul(error,error));
    }
    const auto rms=root(single(ddiv(square_error,static_cast<double>(t.count))));if(!((t.attempts<30?150.:300.)>static_cast<double>(rms))){t.reason=4;return;}
    t.origin=origin;t.direction=direction;t.linear=single(linear);t.quadratic=single(quadratic);t.valid=1;t.hit_distance=0;
    auto range=value<std::uint32_t>(item,12);if(!range)range=static_cast<std::uint32_t>(static_cast<std::int32_t>(option<std::int16_t>(c.options,0x2a6262)));
    const auto current=frame_reads::load<Vector>(node,0x28);const auto position=along_xy(current,origin,direction);
    const auto limit=minimum(add(position,100000.f),add(mul(uint_float(range),100.f),position));
    auto x=add(position,200.f);Vector previous{add(mul(x,direction[0]),origin[0]),add(mul(x,direction[1]),origin[1]),add(mul(mul(t.quadratic,x),x),add(mul(t.linear,x),origin[2]))};
    for(x=add(x,1000.f);limit>x;x=add(x,1000.f)){
        const Vector next{add(mul(x,direction[0]),origin[0]),add(mul(x,direction[1]),origin[1]),add(mul(mul(t.quadratic,x),x),add(mul(x,t.linear),origin[2]))};
        const auto a=relative(previous,c.frame.world),b=relative(next,c.frame.world);Vector hit{},normal{};float distance=0;
        if(geometry::segment_hit(a.data(),b.data(),hit.data(),normal.data(),&distance,context.geometry)){
            t.hit_position={add(integer(std::bit_cast<std::int32_t>(c.frame.world.index_a)),hit[0]),add(integer(std::bit_cast<std::int32_t>(c.frame.world.index_b)),hit[1]),hit[2]};
            t.hit_distance=along_yx(t.hit_position,origin,direction);t.hit_normal=normal;break;
        }
        previous=next;
    }
    t.step=200.f;t.start=sub(position,200.f);const auto end=t.hit_distance>0.f?sub(t.hit_distance,200.f):add(position,100000.f);x=t.start;std::int32_t count=0;
    if(!(end<x))do{
        if(count>=500)break;
        t.points[count++]={add(mul(x,direction[0]),origin[0]),add(mul(x,direction[1]),origin[1]),add(add(mul(t.linear,x),origin[2]),mul(mul(t.quadratic,x),x))};x=add(x,t.step);
    }while(end>=x);
    t.point_count=count;
}
bool update_trajectory(PrimaryDrawContext& context,Trajectory& t,const frame_reads::Primary& node,const object_names::Entry& item){
    const auto& frame=context.common.frame;const auto address=frame_reads::load<std::uint64_t>(node,0);const auto position=frame_reads::load<Vector>(node,0x28);const auto now=f(frame.world.fallback_count);
    const bool fresh=frame_reads::load<std::uint64_t>(node,0x40)==static_cast<std::uint64_t>(frame.time.frame_interval);
    auto initialize=[&]{std::memset(&t,0,sizeof(t));t.address=address;t.history[0]=position;t.timestamps[0]=now;t.next=t.count=1;};
    t.last_used=std::bit_cast<std::int32_t>(context.trajectories.counter);
    if(t.address!=address){if(fresh)initialize();return true;}
    auto last=(t.next+29)%30;
    if(t.count>0){
        if(sub(now,t.timestamps[last])>1.f){if(!fresh)return false;initialize();last=0;}
        if(sub(now,t.timestamps[last])>0.016000001f&&fresh){t.history[t.next]=position;t.timestamps[t.next]=now;t.next=(t.next+1)%30;if(t.count<30)t.count=increment(t.count);}
    }
    if(!t.valid&&t.count==30)fit_trajectory(context,t,node,item);
    return true;
}
Trajectory& choose_trajectory(TrajectoryState& s,std::uint64_t address){
    std::int32_t empty=-1,chosen=-1,oldest=0x7fffffff;
    for(std::int32_t i=0;i<16;++i){auto& t=s.entries[i];if(t.address==address){chosen=i;break;}if(empty<0&&!t.address)empty=i;if(t.last_used<oldest){oldest=t.last_used;chosen=i;}if(i==15&&empty>=0)chosen=empty;}
    return s.entries[chosen];
}
void draw_trajectory(ItemDrawContext& c,const Trajectory& t,const Vector& source,const object_names::Entry& item,std::uint32_t color){
    if(!t.valid||t.point_count<=0)return;
    const auto fraction=div(sub(along_xy(source,t.origin,t.direction),t.start),t.step);const auto from=std::clamp(ceil_integer(fraction),0,t.point_count);
    auto previous=relative(source,c.frame.world);
    for(auto i=from;i<t.point_count;++i){const auto next=relative(t.points[i],c.frame.world);line(c,previous,next,color);previous=next;}
    if(!(t.hit_distance>0.f))return;
    const auto point=relative(t.hit_position,c.frame.world);line(c,previous,point,color);
    auto normal=t.hit_normal;const auto length=root(add(add(mul(normal[1],normal[1]),mul(normal[0],normal[0])),mul(normal[2],normal[2])));
    if(0.0001f>length)normal={0,0,1};else for(auto& x:normal)x=div(x,length);
    Vector first{},second{};tangent_basis(normal.data(),first.data(),second.data());const auto r=radius(item);
    const auto count=std::clamp(ceil_integer(div(mul(maximum(1.f,point_screen_size(point.data(),r,c.camera,c.projection)),f(0x40c90fdbu)),6.f)),8,64);
    const auto step=div(f(0x40c90fdbu),integer(count));draw::Point previous_screen{},screen{};bool was_visible=false;
    for(std::int32_t i=0;i<=count;++i){const auto angle=mul(integer(i),step),cosine=graphics_math::cosine(angle),sine=graphics_math::sine(angle);Vector vertex;
        for(unsigned j=0;j<3;++j)vertex[j]=add(mul(add(mul(sine,second[j]),mul(cosine,first[j])),r),point[j]);
        const auto visible=project_point(vertex.data(),screen,c.camera,c.projection,c.metrics);if(visible&&was_visible)draw::op02(c.writer,previous_screen,screen,color,mul(c.metrics.ui_scale,2.2f));previous_screen=screen;was_visible=visible;
    }
    if(project_point(point.data(),screen,c.camera,c.projection,c.metrics)){
        const auto size=minimum(12.f,maximum(3.f,point_screen_size(point.data(),20.f,c.camera,c.projection)));
        draw::op02(c.writer,{sub(screen.x,size),screen.y},{add(size,screen.x),screen.y},color,1.f);
        draw::op02(c.writer,{screen.x,sub(screen.y,size)},{screen.x,add(size,screen.y)},color,1.f);
    }
}
void projectile_label(ItemDrawContext& c,Vector point,const frame_reads::Primary& node,const object_names::Entry& item,std::uint32_t color){
    point[2]=add(point[2],-15.f);if(!project_point(point.data(),c.bones.projected,c.camera,c.projection,c.metrics))return;
    label(c,item,color,c.metrics.font_sizes[2]);const auto time=frame_reads::load<float>(node,0x20);
    if(!frame_reads::load<std::uint8_t>(node,0x1a)||!(time>0.05f))return;
    const auto y=add(mul(c.metrics.line_heights[2],1.2f),c.bones.projected.y);
    if((item.reserved_06&2)&&value<std::uint32_t>(item,16)<=10){
        const auto fraction=minimum(div(time,5.f),1.f),width=mul(c.metrics.line_heights[2],4.4f),bottom=add(mul(c.metrics.line_heights[2],0.5f),y),x=sub(c.bones.projected.x,mul(width,0.5f));
        draw::op08(c.writer,{sub(x,1.f),sub(y,1.f)},{add(add(x,width),1.f),add(bottom,1.f)},0xffe5f2f1,0.f,0);
        auto tint=0xff4513d7u;if(fraction>0.35f)tint=0xff1a86e0u;if(fraction>0.7f)tint=0xff3f951du;
        draw::op08(c.writer,{x,y},{add(mul(fraction,width),x),bottom},tint,0.f,0);
    }else{const auto arg=std::bit_cast<std::uint64_t>(static_cast<double>(time));draw::formatted_text(c.writer,{c.bones.projected.x,y},color,0xff222222,0,c.metrics.font_sizes[2],0x1200,u"%0.1f",&arg);}
}
}
frame_reads::Primary* find_active_primary(const read_task_tables::Primary& state,std::uint64_t address){
    const auto index=static_cast<std::uint32_t>(((address>>3)*0xfffffff97f4a7c15ull)>>32)&63u;
    for(auto* node=state.buckets+index;node;node=frame_reads::load<frame_reads::Primary*>(*node,0x158))if(frame_reads::load<std::uint64_t>(*node,0)==address&&frame_reads::load<std::uint8_t>(*node,0x15))return node;
    return nullptr;
}
void draw_primary(PrimaryDrawContext& context){
    auto& c=context.common;auto& cache=context.trajectories;
    if(cache.snapshot!=c.frame.cache.generation){++cache.counter;cache.snapshot=c.frame.cache.generation;for(auto& t:cache.entries)if(t.address&&!find_active_primary(context.primary_table,t.address))std::memset(&t,0,sizeof(t));}
    for(std::int32_t i=0;i<c.frame.primary_count;++i){const auto& node=*c.frame.primary[i];const auto kind=frame_reads::load<std::uint8_t>(node,0x14);const auto& item=*object_catalog::lookup(c.catalog,frame_reads::load<std::uint32_t>(node,8),c.remote,c.memory);
        if(kind!=37&&(!*reinterpret_cast<const std::uint8_t*>(item.secondary_name)||!context.vehicles_enabled))continue;
        const auto source=frame_reads::load<Vector>(node,0x28);auto point=relative(source,c.frame.world);const auto x=sub(c.selected.position[0],point[0]),y=sub(c.selected.position[1],point[1]);
        c.state.distance=truncate(div(root(add(mul(y,y),mul(x,x))),100.f));if(c.state.distance<=2&&kind!=37)continue;
        const bool vehicle=static_cast<std::uint8_t>(kind-32)<=1,other=kind<=36&&((0x14c0000000ull>>kind)&1);const auto active=frame_reads::load<std::uint8_t>(node,0x19);
        if(c.hotkeys.battle_mode){const auto show_active=option<std::uint8_t>(c.options,0x2a61b9);if(vehicle&&(!active||!show_active))continue;if(other&&!option<std::uint8_t>(c.options,0x2a61ba)&&(!active||!show_active))continue;}
        else if(c.frame.entity.immediate){if(vehicle||other)continue;}
        if(c.hotkeys.battle_mode||!c.frame.entity.immediate){if(vehicle&&c.state.distance>option<std::int16_t>(c.options,0x2a61c2)&&!active)continue;if(other&&c.state.distance>option<std::int16_t>(c.options,0x2a61c4)&&!active)continue;}
        if(item.kind!=37){
            if(item.kind==35){point[2]=sub(point[2],21.f);if(project_point(point.data(),c.bones.projected,c.camera,c.projection,c.metrics))label(c,item,value<std::uint32_t>(item,8),c.metrics.font_sizes[1]);}
            else if(project_point(point.data(),c.bones.projected,c.camera,c.projection,c.metrics)){
                const auto color=vehicle?c.display.colors[4]:(item.kind==34||item.kind==36||static_cast<std::uint8_t>(item.kind-30)<=1)?c.display.colors[5]:value<std::uint32_t>(item,8);
                label(c,item,color,vehicle||other?integer(option<std::int16_t>(c.options,0x2a622c)):c.metrics.font_sizes[1]);
            }
            continue;
        }
        auto limit=value<std::int32_t>(item,12);if(!limit)limit=option<std::int16_t>(c.options,0x2a6262);if(c.state.distance>limit)continue;
        if(frame_reads::load<std::uint8_t>(node,0x1d)){if(active)continue;}
        else if(!active&&(!frame_reads::load<std::uint8_t>(node,0x1a)||0.05f>=frame_reads::load<float>(node,0x20)))continue;
        auto color=value<std::uint32_t>(item,8);if(!color){std::uint16_t setting;std::memcpy(&setting,item.secondary_name,2);color=rgb565(setting);}
        horizontal_circle(c,point,item,color);
        if(context.geometry.publication.enabled&&(item.reserved_06&4)&&active){auto& trajectory=choose_trajectory(cache,frame_reads::load<std::uint64_t>(node,0));if(!update_trajectory(context,trajectory,node,item))continue;draw_trajectory(c,trajectory,source,item,color);}
        projectile_label(c,point,node,item,color);
    }
}
}
