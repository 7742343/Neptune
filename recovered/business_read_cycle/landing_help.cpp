#include "landing_help.hpp"
#include "../draw_commands/formatted_text.hpp"
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
}
void draw_landing_help(std::int8_t retained_kind,std::uint8_t detailed,
    std::uint32_t language,const LandingHelpParameters& p,const render_metrics::State& m,
    const char16_t*& last_message,font::FontCache& fonts,draw::Writer& writer){
    if(retained_kind<0||detailed)return;
    last_message=language?u"Q / E  Switch Target":u"Q / E  切换目标";
    const auto height=m.line_heights[3];
    const draw::Point position{m.half_width,add(mul(height,p.line_offset),mul(m.half_height,p.text_fraction))};
    const auto width=font::measure_text(fonts,height,last_message,0,nullptr,true);
    const auto horizontal=add(mul(height,p.horizontal_padding),mul(width,p.half));
    const auto vertical=mul(height,p.vertical_padding),inset=mul(m.height_scale,p.inset);
    const draw::Point first{sub(position.x,horizontal),sub(position.y,vertical)};
    const draw::Point end{add(position.x,horizontal),add(add(position.y,height),vertical)};
    draw::op08(writer,first,end,0xffe5f2f1,0,0);
    draw::op08(writer,{add(first.x,inset),add(first.y,inset)},
        {sub(end.x,inset),sub(end.y,inset)},0xff222222,0,0);
    draw::formatted_text(writer,position,0xffe5f2f1,0xff222222,0,height,0x1200,last_message,nullptr);
}
}
