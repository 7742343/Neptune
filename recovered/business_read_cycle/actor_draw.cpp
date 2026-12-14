#include "actor_draw.hpp"
#include "../graphics_math/tangent.hpp"
#include "../remaining_task_stages/rotation_math.hpp"
#include <bit>
#include <smmintrin.h>
namespace neptune::business_read_cycle {
namespace {
using Vector=std::array<float,3>;
template<class T,class O>T get(const O& o,std::size_t off){T v;std::memcpy(&v,reinterpret_cast<const std::uint8_t*>(&o)+off,sizeof(v));return v;}
template<class T>void put(Actor& a,std::size_t off,T v){std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+off,&v,sizeof(v));}
std::uint8_t byte(const Actor& a,std::size_t off){return get<std::uint8_t>(a,off);}
template<class T>T option(const ActorDrawContext& c,std::uint32_t rva){T v;std::memcpy(&v,c.common.options.values.data()+rva-0x2a60e0,sizeof(v));return v;}
bool enabled(const ActorDrawContext& c,std::uint32_t rva){return option<std::uint8_t>(c,rva)!=0;}
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float min(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float max(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float ceil(float a){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(a),0xa));}
float nearest(float a){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(a),8));}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
float abs(float a){return f(std::bit_cast<std::uint32_t>(a)&0x7fffffff);}
float neg(float a){return f(std::bit_cast<std::uint32_t>(a)^0x80000000);}
std::int64_t elapsed(std::int64_t now,std::int64_t then){return std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(now)-static_cast<std::uint64_t>(then));}
const char16_t* text(const Identity& i,std::size_t off){return reinterpret_cast<const char16_t*>(reinterpret_cast<const std::uint8_t*>(&i)+off);}
std::uint64_t units(const char16_t* p){std::uint64_t n=0;while(p[n])++n;return n;}
object_names::Entry& equipment(const Actor& a,ActorDrawContext& c){return *object_catalog::lookup(c.common.catalog,get<std::uint32_t>(a,0x198),c.common.remote,c.common.memory);}
float screen_distance(const Actor& a,std::size_t off,ActorDrawContext& c){const auto x=sub(c.center_x,get<float>(a,off)),y=sub(c.center_y,get<float>(a,off+4));return root(add(mul(x,x),mul(y,y)));}
float single_selection_distance(const Actor& a,ActorDrawContext& c){const auto x=sub(c.center_x,get<float>(a,0x694)),y=sub(c.center_y,get<float>(a,0x698));return root(add(mul(y,y),mul(x,x)));}
float minimum_distance(const Actor& a,ActorDrawContext& c){return min(min(min(screen_distance(a,0x694,c),screen_distance(a,0x39c,c)),screen_distance(a,0x374,c)),screen_distance(a,0x3b0,c));}
ActorAnnotationContext annotation(ActorDrawContext& c){return {c.common.options,c.state.text,c.common.bones,c.common.state,c.common.frame.time.milliseconds,c.common.writer};}
void label(ActorDrawContext& c,const draw::Point& p,std::uint32_t color,const char16_t* format,const std::uint64_t* args,float size){draw::formatted_text(c.common.writer,p,color,0xff222222,0,size,0x1200,format,args);}
void label(ActorDrawContext& c,const draw::Point& p,std::uint32_t color,const char16_t* format,const std::uint64_t* args=nullptr){label(c,p,color,format,args,c.state.text.font_normal);}
void below(ActorDrawContext& c){auto& y=c.common.bones.projected.y;y=add(y,ceil(c.state.text.line_normal));}
void team_icon(const Actor& a,draw::Point p,ActorDrawContext& c){
    const auto value=web_radar_producer::actor_color(c.radar,a);const auto radius=mul(c.state.text.line_small,f(0x3f4f5c29));
    p.x=add(p.x,0.f);p.y=add(mul(c.state.text.line_small,f(0x3ed70a3d)),p.y);
    draw::op13(c.common.writer,p,radius,static_cast<std::uint32_t>(value>>32),static_cast<std::uint32_t>(value),radius);
}
void warning(Actor& a,ActorDrawContext& c){
    const auto now=c.common.frame.time.milliseconds;bool active=false,aiming=false;
    if(!byte(a,0x9c)&&byte(a,0x19f)&&equipment(a,c).kind==38){
        const auto x=sub(c.common.selected.position[0],get<float>(a,0x368)),y=sub(c.common.selected.position[1],get<float>(a,0x36c)),z=sub(c.common.selected.position[2],get<float>(a,0x370));
        const auto flight=div(root(add(add(mul(y,y),mul(x,x)),mul(z,z))),f(0x4788b800));
        const auto dx=sub(x,mul(flight,c.motion.velocity[0])),dy=sub(y,mul(flight,c.motion.velocity[1]));
        const auto length=root(add(mul(dy,dy),mul(dx,dx)));
        if(length>1000.f){
            auto angle=sub(get<float>(a,0x244),remaining_task_stages::rotation_math::arctangent2(dy,dx));
            if(f(0xc0c90fdb)>angle){do{angle=add(angle,f(0x40c90fdb));}while(f(0xc0c90fdb)>angle);}
            else while(angle>f(0x40c90fdb))angle=add(angle,f(0xc0c90fdb));
            angle=abs(angle);const auto tangent=graphics_math::tangent(angle);
            aiming=f(0x3ec90fdb)>angle&&80.f>mul(tangent,length);
        }
    }
    if(aiming)active=elapsed(now,get<std::int64_t>(a,0x258))>300;else put(a,0x258,now);
    put(a,0x256,static_cast<std::uint8_t>(active));
    if(active){put(a,0x268,now);put(a,0x260,std::uint8_t{1});}
    else if(elapsed(now,get<std::int64_t>(a,0x268))>6000||byte(a,0x9c))put(a,0x260,std::uint8_t{0});
}
std::uint32_t color(const Actor& a,const Identity& id,const identity_task_advance::Tracked* tracked,ActorDrawContext& c){
    const auto kills=option<std::int16_t>(c,0x2a6214),damage=option<std::int16_t>(c,0x2a6216);
    const bool dangerous=tracked&&(get<float>(*tracked,0x9c)>=integer(kills)||get<float>(*tracked,0xa0)>=integer(damage));
    const bool current=get<std::int32_t>(id,0x29)>=kills+2||get<float>(id,0x40)>=integer(damage+150);
    std::uint32_t out;
    if(byte(a,0x1b)){
        if(byte(a,0x1c))out=c.state.colors[2];
        else if(byte(a,0x18)==10)out=0xff8bc8ab;
        else if(byte(a,0x18)==12)out=byte(a,0x20)==1?0xffe5f2f1:0xff4513d7;
        else out=0xff7b7877;
    }else{
        if(byte(a,0x49)&4)out=0xffdca333;
        else if(byte(a,0x9c))out=c.state.colors[1];
        else if(get<std::uint8_t>(id,0x28))out=0xff1a86e0;
        else out=dangerous||current?c.state.colors[2]:c.state.colors[0];
        if(!byte(a,0x9c))if(const auto* flag=identity_task_advance::lookup_flags(c.radar.tracked,get<std::uint32_t>(id,0x124))){
            if(flag->flags&3)out=c.state.colors[flag->flags&1?3:4];
            else if((flag->flags&4)&&static_cast<int>(flag->retained)>=option<std::int16_t>(c,0x2a6220))out=c.state.colors[5];
        }
    }
    if(enabled(c,0x2a61d4)&&byte(a,0x260))out=(c.draw_ticks/c.clock_divisor)%600<300?0xff4513d7:0xff3f951d;
    return out;
}
void upper_labels(Actor& a,const Identity& id,bool brief,std::uint32_t shade,ActorDrawContext& c){
    auto& p=c.common.bones.projected;const auto& t=c.state.text;const bool npc=byte(a,0x1b)!=0;auto ann=annotation(c);
    p.x=ceil(p.x);p.y=sub(ceil(p.y),3.f);bool team=false,health=false;
    object_names::Entry* icon=nullptr;
    if(!brief){
        if(enabled(c,0x2a61fb)&&option<std::int16_t>(c,0x2a61fe)==0&&get<float>(a,0xc0)!=f(0x3f9e0610)&&get<float>(a,0xd0)!=f(0x3f9e0610)){
            health=true;const auto base=ceil(mul(t.line_normal,.2f)),thickness=add(base,base);
            p.y=sub(p.y,add(ceil(mul(t.line_normal,.6f)),max(6.f,thickness)));
            if(enabled(c,0x2a61fa)&&!npc&&!enabled(c,0x2a61f7)){
                const auto x=add(sub(sub(neg(ceil(mul(t.line_normal,1.7f))),ceil(mul(t.line_small,f(0x3f4f5c29)))),ceil(mul(t.line_normal,.05f))),p.x);
                team_icon(a,{x,add(sub(thickness,mul(t.line_small,f(0x3ed70a3d))),p.y)},c);team=true;
            }
            draw_actor_health(a,{add(p.x,0.f),add(ceil(mul(t.line_normal,.2f)),p.y)},false,0.f,ann);
        }
        if(!npc){
            if(enabled(c,0x2a61f7)&&get<std::uint8_t>(id,0x180)){
                p.y=sub(p.y,ceil(mul(health?1.f:1.2f,t.line_normal)));
                const bool clan=enabled(c,0x2a61f6);const char16_t* name=text(id,clan?0x128:0x4c);auto length=units(name);
                const auto cap=static_cast<std::uint64_t>(static_cast<std::int64_t>(option<std::int16_t>(c,0x2a61f8)))+(clan?units(text(id,0xb8))+1:0);
                std::array<char16_t,120> temporary;
                if(cap<length){length=cap;std::memcpy(temporary.data(),name,static_cast<std::size_t>(length)*2);temporary[static_cast<std::size_t>(length)]=0;name=temporary.data();}
                auto position=p;
                if(enabled(c,0x2a61fa)){
                    const auto width=font::measure_text(c.fonts,t.font_normal,name,length,nullptr,true);
                    const auto x=add(sub(sub(neg(nearest(mul(width,.5f))),ceil(mul(mul(t.line_small,f(0x3f4f5c29)),.5f))),ceil(mul(t.line_normal,.05f))),p.x);
                    team_icon(a,{x,add(p.y,0.f)},c);team=true;
                    position={add(ceil(mul(mul(t.line_small,f(0x3f4f5c29)),.5f)),p.x),add(p.y,0.f)};
                }
                label(c,position,shade,name);
            }
            if(enabled(c,0x2a6204))draw_actor_level(id,shade,false,ann);
        }
        if(!byte(a,0x9c)&&byte(a,0x19f)&&option<std::int16_t>(c,0x2a61f2)!=2){
            auto& entry=equipment(a,c);
            if(entry.kind==38||entry.kind==39){
                if(option<std::int16_t>(c,0x2a61f2)!=0&&static_cast<std::uint32_t>(entry.reserved_08))icon=&entry;
                else{
                    p.y=sub(p.y,ceil(t.line_normal));
                    if(enabled(c,0x2a61fa)&&!npc&&!team){
                        const auto width=font::measure_text(c.fonts,t.font_normal,entry.name,0,nullptr,true);
                        const auto x=add(sub(sub(neg(nearest(mul(width,.5f))),ceil(mul(t.line_small,f(0x3f4f5c29)))),ceil(mul(t.line_normal,.05f))),p.x);
                        team_icon(a,{x,add(p.y,0.f)},c);team=true;
                    }
                    label(c,p,shade,entry.name);
                }
            }
        }
    }
    if(enabled(c,0x2a6207))draw_actor_distance(a,id,shade,false,ann);
    bool standalone=false;
    if(!npc&&enabled(c,0x2a61fa)&&!team){standalone=true;p.y=sub(p.y,ceil(mul(t.line_normal,1.3f)));team_icon(a,{p.x,p.y},c);}
    if(icon){
        const auto height=div(mul(mul(t.line_normal,1.6f),integer(option<std::int16_t>(c,0x2a61f4))),100.f);
        p.y=sub(p.y,ceil(add(sub(mul(height,.5f),mul(t.line_normal,.1f)),standalone?mul(t.line_normal,.3f):0.f)));
        draw::op0e(c.common.writer,static_cast<std::uint32_t>(icon->reserved_08),p,{0.f,height},{f(0x7f7fffff),height},0xffe5f2f1,0,0.f);
    }
    const auto height=ceil(mul(t.line_normal,2.f));std::array<std::uint32_t,2> icons{};unsigned count=0;
    if(!npc&&get<std::uint8_t>(id,0x28))icons[count++]=get<std::uint8_t>(id,0x28)==1?0x28803e23:0xb8b8fe6c;
    if(c.radar.tasks.object.data_valid&&c.radar.tasks.object.aux_ready==1&&!npc&&get<std::uint32_t>(a,0x58)==static_cast<std::uint32_t>(c.radar.tasks.object.reference))icons[count++]=0x5441bb87;
    if(count){
        p.y=sub(p.y,add(add(mul(height,.6f),standalone?mul(t.line_normal,.3f):0.f),icon?mul(t.line_normal,.5f):0.f));
        const auto gap=ceil(mul(height,.2f));const auto first=add(sub(p.x,mul(add(mul(integer(static_cast<int>(count)-1),gap),mul(integer(static_cast<int>(count)),height)),.5f)),mul(height,.5f));
        for(unsigned i=0;i<count;++i)draw::op0e(c.common.writer,icons[i],{add(mul(integer(static_cast<int>(i)),add(height,gap)),first),p.y},{0.f,height},{f(0x7f7fffff),height},0xffe5f2f1,0,0.f);
    }
}
void lower_labels(Actor& a,const Identity& id,const identity_task_advance::Tracked* tracked,bool brief,std::uint32_t shade,ActorDrawContext& c){
    auto& p=c.common.bones.projected;auto ann=annotation(c);const auto& t=c.state.text;const bool npc=byte(a,0x1b)!=0;
    p.x=ceil(p.x);p.y=sub(ceil(p.y),ceil(mul(t.line_normal,.6f)));
    if(!brief&&enabled(c,0x2a61fb)&&option<std::int16_t>(c,0x2a61fe)==1&&get<float>(a,0xc0)!=f(0x3f9e0610)){
        p.y=add(ceil(t.line_normal),p.y);draw_actor_health(a,p,false,0.f,ann);p.y=sub(p.y,ceil(mul(t.line_normal,.2f)));
    }
    if(!enabled(c,0x2a6207))draw_actor_distance(a,id,shade,true,ann);
    if(!brief&&!npc){
        if(!enabled(c,0x2a6204))draw_actor_level(id,shade,true,ann);
        const bool rank=enabled(c,0x2a6212),kda=enabled(c,0x2a6213);
        if((rank||kda)&&tracked){
            below(c);const auto* name=reinterpret_cast<const char16_t*>(reinterpret_cast<const std::uint8_t*>(tracked)+(c.common.catalog.language?0x72:0x52));
            const bool named=get<std::int32_t>(*tracked,0x94)!=0;
            if(kda){const std::uint64_t args[]{reinterpret_cast<std::uintptr_t>(name),std::bit_cast<std::uint64_t>(static_cast<double>(get<float>(*tracked,0x9c)))};label(c,p,shade,rank&&named?u"%s (%0.1f)":u"KDA (%0.1f)",rank&&named?args:args+1);}
            else if(named)label(c,p,shade,name);
        }
    }
    if(!npc){
        if(get<std::uint8_t>(id,0x28)){below(c);c.common.hotkeys.last_message=get<std::uint8_t>(id,0x28)==1?(c.common.catalog.language?u"Partner":u"合作者"):(c.common.catalog.language?u"Leader":u"领导者");label(c,p,shade,c.common.hotkeys.last_message);}
        if(byte(a,0x49)&4){below(c);c.common.hotkeys.last_message=c.common.catalog.language?u"Offline":u"掉线";label(c,p,shade,c.common.hotkeys.last_message);}
        if(get<float>(id,0x40)>700.f&&enabled(c,0x2a6209)){below(c);c.common.hotkeys.last_message=c.common.catalog.language?u"Dam %d":u"伤害 %d";const std::uint64_t amount=static_cast<std::uint32_t>(_mm_cvttss_si32(_mm_set_ss(get<float>(id,0x40))));label(c,p,shade,c.common.hotkeys.last_message,&amount);}
    }
    if(!brief&&enabled(c,0x2a6208)&&!npc&&get<std::int32_t>(a,0x64)>0){below(c);const std::uint64_t amount=get<std::uint32_t>(a,0x64);label(c,p,0xff3f951d,u"⊙%d",&amount,t.font_large);}
}
void selection(Actor& a,ActorDrawContext& c){
    const auto distance=c.common.state.distance;const bool scheduled=c.common.frame.selection.scheduled!=0;
    if(!((c.common.frame.controls.ready_a&&distance<=std::bit_cast<std::int16_t>(c.view.control_value))||(scheduled&&distance>50)))return;
    if(c.object.previous_config[3]==10||scheduled){
        if(byte(a,0x255))return;
        if(!c.aim.retained_horizontal||scheduled){
            const auto point=get<Vector>(a,0x368);project_clamped(point.data(),c.common.bones.projected,0.f,c.common.camera,c.common.projection,c.common.metrics);
            const auto error=abs(sub(c.common.bones.projected.x,c.common.metrics.half_width));
            if(!(c.state.score>error)||!(mul(c.common.metrics.half_width,.15f)>error))return;
            c.state.score=error;
        }else if(&a!=c.aim.target)return;
    }else{
        if(!byte(a,0x1ac)||(!byte(a,0x69d)&&!byte(a,0x898)))return;
        const bool fixed=c.aim.retained&&!enabled(c,0x2a6135);if(fixed && &a!=c.aim.target)return;
        if(!byte(a,0x9c)){if(c.state.prefer_downed)return;}
        else if(!c.state.prefer_downed&&distance<=option<std::int16_t>(c,0x2a60f4))return;
        if(!fixed){
            const auto error=!byte(a,0x1e)&&byte(a,0x18)!=10?minimum_distance(a,c):single_selection_distance(a,c);
            const auto score=mul(add(div(12.f,max(get<float>(a,0x250),8.f)),1.f),error);
            if(c.state.fallback_score>score){c.state.fallback_score=score;c.state.fallback=&a;}
            if(!(c.state.score>score)||!(c.common.display.radius>error))return;
            c.state.score=score;
        }
    }
    c.state.selected=&a;
}
}
void project_clamped(const float* point,draw::Point& out,float margin,const frame_results::Outputs& camera,const ProjectionState& p,const render_metrics::State& metrics){
    Vector origin,relative,transformed;std::memcpy(origin.data(),camera.position.data(),12);for(unsigned i=0;i<3;++i)relative[i]=sub(point[i],origin[i]);matrix_point(transformed.data(),relative.data(),p.matrix.data());
    if(f(0x33d6bf95)>transformed[2])out={0,0};
    const auto x=add(div(mul(transformed[0],p.x_scale),transformed[2]),metrics.half_width),y=sub(metrics.half_height,div(mul(transformed[1],p.y_scale),transformed[2]));
    out.x=0.f>x?0.f:min(metrics.width,x);out.y=margin>y?margin:min(sub(metrics.height,margin),y);
}
void draw_actor(Actor& a,ActorDrawContext& c){
    if(!byte(a,0x89)||(byte(a,0x8d)&&!c.actors.force)||byte(a,0x8e))return;
    warning(a,c);const auto x=sub(c.common.selected.position[0],get<float>(a,0x368)),y=sub(c.common.selected.position[1],get<float>(a,0x36c));
    const auto distance=_mm_cvttss_si32(_mm_set_ss(div(root(add(mul(y,y),mul(x,x))),100.f)));c.common.state.distance=distance;
    if(distance<200){++c.state.nearby_count;if(distance<c.state.nearest_distance){c.state.nearest_distance=distance;c.state.nearest=&a;}}
    put(a,0x1ac,static_cast<std::uint8_t>(abs(sub(c.common.selected.scalar,get<float>(a,0x1a8)))<f(0x3d75c28f)));
    project_actor_joints(a,c.visibility);sample_actor_ring(a,c.visibility);update_actor_visibility(a,c.visibility);
    if(!c.blocked&&!byte(a,0x254)&&distance<=option<std::int16_t>(c,0x2a61c0)&&!(byte(a,0x1b)&&enabled(c,0x2a61f0))){
        const bool brief=byte(a,0x1d)||byte(a,0x21)||(distance>option<std::int16_t>(c,0x2a61ec)&&minimum_distance(a,c)>mul(div(integer(option<std::int16_t>(c,0x2a61ee)),100.f),c.common.metrics.half_height));
        const auto& id=identity(c.radar.identities,get<std::uint64_t>(a,0x40),get<std::uint32_t>(a,0x28));const auto* tracked=byte(a,0x1b)?nullptr:web_radar_producer::find_tracked(c.radar,get<std::uint32_t>(id,0x124));
        const auto shade=color(a,id,tracked,c);auto point=get<Vector>(a,0x1cc);
        if(byte(a,0x1ac)||get<float>(a,0x250)>c.common.metrics.line_heights[2])point[2]=add(get<float>(a,0x690),15.f);
        else{point[0]=add(point[0],0.f);point[1]=add(point[1],0.f);point[2]=add(point[2],180.f);}
        if(project_point(point.data(),c.common.bones.projected,c.common.camera,c.common.projection,c.common.metrics))upper_labels(a,id,brief,shade,c);
        point=get<Vector>(a,0x1cc);point[2]=add(point[2],-15.f);
        if(project_point(point.data(),c.common.bones.projected,c.common.camera,c.common.projection,c.common.metrics))lower_labels(a,id,tracked,brief,shade,c);
        if(!brief&&enabled(c,0x2a61fb)&&option<std::int16_t>(c,0x2a61fe)>=2&&get<float>(a,0xc0)!=f(0x3f9e0610)){
            const auto length=mul(sub(get<float>(a,0x378),get<float>(a,0x698)),1.05f);
            const auto offset=ceil(add(mul(mul(get<float>(a,0x250),.85f),.5f),mul(c.common.metrics.line_heights[2],.25f)));
            const draw::Point place{add(mul(offset,option<std::int16_t>(c,0x2a61fe)==2?-1.f:1.f),get<float>(a,0x374)),sub(get<float>(a,0x378),ceil(mul(length,.5f)))};
            auto ann=annotation(c);draw_actor_health(a,place,true,length,ann);
        }
        auto ann=annotation(c);draw_actor_damage(a,get<draw::Point>(a,0x694),get<float>(a,0x250),c.state.text.line_normal,ann);
    }
    selection(a,c);
}
void draw_inactive_actor_damage(Actor& a,ActorDrawContext& c){
    if(!byte(a,0x8b)||byte(a,0x21)||byte(a,0x8d)||byte(a,0x8e))return;
    const auto point=get<Vector>(a,0x688);draw::Point projected;
    if(!project_point(point.data(),projected,c.common.camera,c.common.projection,c.common.metrics))return;
    const auto size=point_screen_size(point.data(),100.f,c.common.camera,c.common.projection);auto ann=annotation(c);
    draw_actor_damage(a,projected,size,c.common.metrics.line_heights[1],ann);
}
}
