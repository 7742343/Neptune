#include "actor_frame.hpp"
#include <bit>
#include <smmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T option(const config::Storage& c,std::uint32_t rva){T v;std::memcpy(&v,c.values.data()+rva-0x2a60e0,sizeof(v));return v;}
float scale(float value,float numerator,float denominator){
    const auto product=_mm_mul_ss(_mm_set_ss(value),_mm_set_ss(numerator));
    return _mm_cvtss_f32(_mm_round_ps(_mm_div_ss(product,_mm_set_ss(denominator)),0xa));
}
std::uint32_t color(std::uint16_t v){return 0xff000000u|((v&31u)*255u/31u<<16)|(((v>>5)&63u)*255u/63u<<8)|((v>>11)&31u)*255u/31u;}
void active(void* user,Actor& actor){draw_actor(actor,*static_cast<ActorDrawContext*>(user));}
void inactive(void* user,Actor& actor){draw_inactive_actor_damage(actor,*static_cast<ActorDrawContext*>(user));}
}
void draw_actor_frame(ActorFrameContext& c){
    auto& d=c.drawing;auto& s=d.state;const auto& options=d.common.options;const auto& metrics=d.common.metrics;
    s.score=std::bit_cast<float>(0x7f7fffffu);s.selected=nullptr;s.fallback_score=std::bit_cast<float>(0x7f7fffffu);s.fallback=nullptr;
    s.prefer_downed=option<std::uint8_t>(options,0x2a60f1)&&ui::interaction::combined_key(c.keys,option<std::int16_t>(options,0x2a60f2));
    auto& text=s.text;text.font_normal=static_cast<float>(option<std::int16_t>(options,0x2a620a));
    text.font_small=scale(text.font_normal,metrics.font_sizes[0],metrics.font_sizes[1]);
    text.font_large=scale(text.font_normal,metrics.font_sizes[2],metrics.font_sizes[1]);
    text.line_normal=scale(text.font_normal,metrics.line_heights[1],metrics.font_sizes[1]);
    text.line_small=scale(text.font_normal,metrics.line_heights[0],metrics.font_sizes[1]);
    text.line_large=scale(text.font_normal,metrics.line_heights[2],metrics.font_sizes[1]);
    constexpr std::uint32_t rvas[]{0x2a61e8,0x2a61ea,0x2a6218,0x2a6222,0x2a6224,0x2a6226};
    for(unsigned i=0;i<6;++i)s.colors[i]=color(option<std::uint16_t>(options,rvas[i]));
    s.nearby_count=0;s.nearest_distance=0x7fffffff;
    if(!d.common.frame.entity.immediate&&!c.suppress_actors){
        business::visit(c.actors,{&d,active});
        if(!d.common.frame.entity.immediate&&!c.suppress_actors)business::visit(c.actors,{&d,inactive});
    }
    c.selected_valid=s.selected!=nullptr;d.aim.target=s.selected?s.selected:s.fallback;
}
}
