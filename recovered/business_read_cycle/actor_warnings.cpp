#include "actor_warnings.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T option(const config::Storage& c,std::uint32_t rva){T v;std::memcpy(&v,c.values.data()+rva-0x2a60e0,sizeof(v));return v;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
std::uint8_t byte(const Actor& actor,std::size_t offset){return business::field<std::uint8_t>(actor,offset);}
void collect(Actor& a,ActorWarningContext& c,bool outside){
    auto& s=c.state;auto& d=c.drawing;
    if(s.count>=3||!byte(a,0x89)||(byte(a,0x8d)&&!d.actors.force)||byte(a,0x8e)||!byte(a,0x260)||(byte(a,0x254)!=0)!=outside)return;
    const auto color=web_radar_producer::actor_color(d.radar,a);const auto low=static_cast<std::uint32_t>(color);
    for(std::int32_t i=0;i<s.count;++i)if(s.colors[i]==low)return;
    s.colors[s.count]=low;s.backgrounds[s.count]=static_cast<std::uint32_t>(color>>32);s.outside[s.count]=outside;++s.count;
}
void visit_outside(void* user,Actor& actor){collect_outside_warning(actor,*static_cast<ActorWarningContext*>(user));}
void visit_aimed(void* user,Actor& actor){collect_aimed_warning(actor,*static_cast<ActorWarningContext*>(user));}
}
void collect_outside_warning(Actor& a,ActorWarningContext& c){collect(a,c,true);}
void collect_aimed_warning(Actor& a,ActorWarningContext& c){collect(a,c,false);}
void draw_actor_warnings(ActorWarningContext& c){
    auto& d=c.drawing;auto& s=c.state;const auto& options=d.common.options;
    if(!option<std::uint8_t>(options,0x2a61cc))return;
    const auto size=c.font_size;s.count=0;s.font=size;s.line=mul(size,1.6f);s.icon=size;s.radius=mul(size,.5f);s.diameter=add(s.radius,s.radius);
    s.gap=mul(size,.35f);s.minor_gap=mul(size,.175f);s.chinese=d.common.catalog.language==0;
    s.outside_width=mul(size,s.chinese?3.f:8.f);s.aimed_width=s.chinese?size:mul(size,8.f);s.suffix_width=s.chinese?add(size,size):mul(size,3.3f);
    business::visit(c.actors,{&c,visit_outside});business::visit(c.actors,{&c,visit_aimed});
    auto y=d.common.metrics.half_height;
    if(option<std::int16_t>(options,0x2a61d0)==0)y=mul(y,.2f);
    else y=sub(sub(mul(y,1.6f),s.font),mul(integer(s.count-1),s.line));
    const auto color=(d.draw_ticks/d.clock_divisor)%600<300?0xff4513d7u:0xff3f951du;
    for(std::int32_t i=0;i<s.count;++i){
        const auto width=s.outside[i]?s.outside_width:s.aimed_width;
        const auto total=add(add(add(add(s.gap,width),s.diameter),s.gap),s.suffix_width);
        auto x=sub(d.common.metrics.half_width,mul(total,.5f));const auto line_y=add(mul(integer(i),s.line),y);
        const char16_t* text=s.outside[i]?(s.chinese?u"视野外":u"Outsight"):(s.chinese?u"被":u"Aimed by");
        draw::formatted_text(d.common.writer,{add(mul(width,.5f),x),line_y},color,0xff222222,0,s.font,0x1200,text,nullptr);
        x=add(x,width);
        draw::op13(d.common.writer,{add(add(x,s.gap),s.radius),add(mul(s.font,.5f),line_y)},s.radius,s.backgrounds[i],s.colors[i],s.radius);
        x=add(x,s.gap);x=add(x,s.diameter);x=add(x,s.gap);x=add(x,mul(s.suffix_width,.5f));
        draw::formatted_text(d.common.writer,{x,line_y},color,0xff222222,0,s.font,0x1200,s.chinese?u"瞄准":u" now",nullptr);
    }
}
}
