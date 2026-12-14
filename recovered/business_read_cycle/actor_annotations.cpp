#include "actor_annotations.hpp"
#include "../text_geometry/text_geometry.hpp"
#include <bit>
#include <smmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T,class O>T get(const O& object,std::size_t off){T out;std::memcpy(&out,reinterpret_cast<const std::uint8_t*>(&object)+off,sizeof(out));return out;}
template<class T>T option(const config::Storage& c,std::uint32_t rva){T out;std::memcpy(&out,c.values.data()+rva-0x2a60e0,sizeof(out));return out;}
float f(std::uint32_t bits){return std::bit_cast<float>(bits);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float ceil(float a){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(a),0xa));}
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
float integer64(std::int64_t a){return _mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),a));}
void shift(bool below,ActorAnnotationContext& c){const auto height=ceil(c.text.line_normal);c.bones.projected.y=below?add(c.bones.projected.y,height):sub(c.bones.projected.y,height);}
void label(const char16_t* format,const std::uint64_t* args,std::uint32_t color,ActorAnnotationContext& c){draw::formatted_text(c.writer,c.bones.projected,color,0xff222222,0,c.text.font_normal,0x1200,format,args);}
}
void draw_actor_health(const Actor& actor,draw::Point point,bool vertical,float length,ActorAnnotationContext& c){
    const bool downed=get<std::uint8_t>(actor,0x9c)!=0;
    float health=get<float>(actor,0xd0);if(!downed||health==f(0x3f9e0610))health=get<float>(actor,0xc0);
    const auto fraction=div(health,100.f);float ratio;std::uint32_t a,b;
    if(!(fraction>f(0x3f2aaab0))){a=0xff00e6fe;b=0xff4513d7;ratio=div(fraction,f(0x3f2aaab0));}
    else{a=0xff3f951d;b=0xff00e6fe;ratio=div(sub(fraction,f(0x3f2aaab0)),f(0x3eaaaa9f));}
    const auto color=neptune::geometry::color_lerp(a,b,sub(1.f,ratio));
    const auto scale=vertical?mul(length,.5f):mul(c.text.line_normal,1.5f);
    auto extent=ceil(div(mul(integer(option<std::int16_t>(c.options,0x2a6200)),scale),100.f));
    if(!vertical&&get<std::uint8_t>(actor,0x1b))extent=ceil(mul(extent,.75f));
    const auto base=ceil(mul(c.text.line_normal,f(0x3e4ccccd))),thickness=maximum(6.f,add(base,base));
    const auto half=ceil(mul(thickness,.5f));
    draw::Point low{sub(point.x,vertical?half:extent),sub(point.y,vertical?extent:0.f)};
    draw::Point high{add(vertical?half:extent,point.x),add(vertical?extent:thickness,point.y)};
    const auto style=option<std::int16_t>(c.options,0x2a61fc);
    if(style<=1)draw::op07(c.writer,low,high,0xff222222,0.f,0,1.f);else draw::op08(c.writer,low,high,0xff222222,0.f,0);
    const auto padding=integer((static_cast<std::uint16_t>(style)&0xfffd)?2:1);
    const auto half_fill=sub(extent,padding),fill_length=ceil(mul(add(half_fill,half_fill),fraction)),fill_thickness=sub(thickness,add(padding,padding));
    if(vertical){high.x=sub(high.x,padding);high.y=sub(high.y,padding);low.x=sub(high.x,fill_thickness);low.y=sub(high.y,fill_length);}
    else{low.x=add(padding,low.x);low.y=add(padding,low.y);high.x=add(low.x,fill_length);high.y=add(low.y,fill_thickness);}
    draw::op08(c.writer,low,high,downed?0xff4513d7:color,0.f,0);
}
void draw_actor_damage(Actor& actor,draw::Point point,float scale,float height,ActorAnnotationContext& c){
    if(!option<std::uint8_t>(c.options,0x2a62b8))return;
    const auto timestamp=get<std::int64_t>(actor,0x140);if(timestamp<=0)return;
    const auto amount=get<float>(actor,0x138);if(0.f>=amount)return;
    const auto elapsed=std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(c.now)-static_cast<std::uint64_t>(timestamp));
    const auto duration=option<std::int16_t>(c.options,0x2a62c0);auto damage=_mm_cvttss_si32(_mm_set_ss(amount));
    if(elapsed>=duration||damage<option<std::int16_t>(c.options,0x2a62be)){const std::int64_t zero=0;std::memcpy(reinterpret_cast<std::uint8_t*>(&actor)+0x140,&zero,8);return;}
    const auto initial=integer(option<std::int16_t>(c.options,0x2a62ba)),minimum=integer(option<std::int16_t>(c.options,0x2a62bc));
    const auto progress=div(integer64(elapsed),integer64(duration));const auto interpolated=sub(initial,mul(sub(initial,minimum),progress));
    const auto font=maximum(minimum,mul(ceil(add(interpolated,interpolated)),.5f));
    const auto opacity=progress<f(0x3f333333)?1.f:sub(1.f,div(sub(progress,f(0x3f333333)),f(0x3e99999a)));
    const auto alpha=static_cast<std::uint32_t>(_mm_cvttss_si64(_mm_set_ss(mul(opacity,255.f))));
    const auto packed=option<std::uint16_t>(c.options,0x2a62c2);
    const auto rgb=(((packed&31u)*255u/31u)<<16)|((((packed>>5)&63u)*255u/63u)<<8)|(((packed>>11)&31u)*255u/31u);
    const draw::Point position{add(maximum(height,mul(scale,f(0x3ecccccd))),add(mul(height,f(0x3f99999a)),point.x)),sub(add(maximum(height,mul(scale,f(0x3e4ccccd))),point.y),mul(mul(height,2.5f),progress))};
    if(!damage)damage=1;
    const std::uint64_t value=static_cast<std::uint32_t>(damage);
    draw::formatted_text(c.writer,position,rgb|(alpha<<24),0x222222|(alpha<<24),0,font,0x1200,u"-%d",&value);
}
void draw_actor_level(const Identity& identity,std::uint32_t color,bool below,ActorAnnotationContext& c){
    const auto rank=get<std::int32_t>(identity,0x35);const auto show_rank=option<std::uint8_t>(c.options,0x2a6203);
    if(!option<std::uint8_t>(c.options,0x2a6202)){
        if(!show_rank||(rank>1&&rank<4))return;
        shift(below,c);const std::uint64_t arg=static_cast<std::uint32_t>(rank);label(u"R.%d",&arg,color,c);return;
    }
    const auto level=get<std::uint32_t>(identity,0x31)-500u+get<std::uint32_t>(identity,0x2d)*500u;if(!level)return;
    shift(below,c);const std::uint64_t args[]{level,static_cast<std::uint32_t>(rank)};
    label(show_rank&&(rank<2||rank>3)?u"Lv.%d R.%d":u"Lv.%d",args,color,c);
}
void draw_actor_distance(const Actor& actor,const Identity& identity,std::uint32_t color,bool below,ActorAnnotationContext& c){
    const bool npc=get<std::uint8_t>(actor,0x1b)!=0;const auto kills=get<std::int32_t>(identity,0x29);const auto show_kills=option<std::uint8_t>(c.options,0x2a6206);
    if(!option<std::uint8_t>(c.options,0x2a6205)){
        if(npc||!show_kills||kills<1)return;
        shift(below,c);const std::uint64_t arg=static_cast<std::uint32_t>(kills);label(u"K.%d",&arg,color,c);return;
    }
    shift(below,c);const std::uint64_t args[]{static_cast<std::uint32_t>(c.items.distance),static_cast<std::uint32_t>(kills)};
    label(!npc&&show_kills&&kills>0?u"%dM K.%d":npc?u"%d":u"%dM",args,color,c);
}
}
