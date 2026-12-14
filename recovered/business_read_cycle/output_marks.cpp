#include "output_marks.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
std::int16_t word(const config::Storage& s,unsigned r){std::int16_t v;std::memcpy(&v,s.values.data()+r-0x2a60e0,2);return v;}
}
void draw_output_marks(OutputMarksContext& c){
    if(c.camera.detail_enabled)return;
    const auto& options=c.options.values;const auto& e=c.entry;
    float amount;std::memcpy(&amount,c.object.current_results.data()+0x2a66dc-0x2a66c1,4);
    if(options[4]&&(!e.ready_snapshot||amount==0.f)&&!e.block_b&&
       (!business::field<std::uint64_t>(*e.selected,0x160)||business::field<std::int32_t>(*e.selected,0x168)==-1)){
        const auto radius=mul(c.metrics.ui_scale,std::bit_cast<float>(0x404ccccdu));
        draw::op0a(c.writer,{c.center_x,c.center_y},add(radius,1.f),0xff222222,0);
        draw::op0a(c.writer,{c.center_x,c.center_y},radius,0xffa6a3a1,0);
    }
    if(!e.ready||!c.object.previous_config[0]||!options[0xa]||e.block_b)return;
    const auto color=static_cast<std::uint16_t>(word(c.options,0x2a60ec));
    const auto rgba=0xff000000u|((color&31u)*255u/31u<<16)|(((color>>5)&63u)*255u/63u<<8)|((color>>11)&31u)*255u/31u;
    const auto thickness=div(mul(static_cast<float>(word(c.options,0x2a60ee)),std::bit_cast<float>(0x402ccccdu)),100.f);
    draw::op09(c.writer,{c.metrics.half_width,c.metrics.half_height},c.display.radius,rgba,0,thickness);
}
}
