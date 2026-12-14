#include "actor_overlay_parameters.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T option(const config::Storage& c,std::uint32_t rva){T v;std::memcpy(&v,c.values.data()+rva-0x2a60e0,sizeof(v));return v;}
std::uint32_t color(std::uint16_t v){return 0xff000000u|((v&31u)*255u/31u<<16)|(((v>>5)&63u)*255u/63u<<8)|((v>>11)&31u)*255u/31u;}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
}
void prepare_actor_overlay(ActorOverlayParameters& s,const config::Storage& options,const render_metrics::State& metrics){
    const bool visible=option<std::uint8_t>(options,0x2a61e6)!=0,occluded=option<std::uint8_t>(options,0x2a61e7)!=0;
    s.visible=visible?0:color(option<std::uint16_t>(options,0x2a61de));s.occluded=occluded?0:color(option<std::uint16_t>(options,0x2a61e0));
    s.downed_visible=visible?0:color(option<std::uint16_t>(options,0x2a61e2));s.downed_occluded=occluded?0:color(option<std::uint16_t>(options,0x2a61e4));
    s.stroke_scale=mul(div(static_cast<float>(option<std::int16_t>(options,0x2a61dc)),15.f),metrics.ui_scale);
    s.arrow_size=div(mul(mul(metrics.height_scale,20.f),static_cast<float>(option<std::int16_t>(options,0x2a61d6))),100.f);
    s.warning_font=static_cast<float>(option<std::int16_t>(options,0x2a61ce));
}
}
