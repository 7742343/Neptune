#include "render_metrics.hpp"
#include <cstring>
#include <smmintrin.h>
namespace neptune::render_metrics {
namespace {
float difference(std::int32_t end,std::int32_t start){
    const auto bits=static_cast<std::uint32_t>(end)-static_cast<std::uint32_t>(start);
    std::int32_t value;std::memcpy(&value,&bits,sizeof(value));
    return _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(value)));
}
float ceiling(float value){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(value),10));}
}
void dimensions(State& s,const Rectangle& r){
    s.width=difference(r.right,r.left);s.height=difference(r.bottom,r.top);
    s.half_width=s.width*0.5f;s.half_height=s.height*0.5f;
    s.height_scale=s.height/1080.0f;s.ui_scale=s.height>1440.0f?s.height/1440.0f:1.0f;
    s.font_sizes[0]=ceiling(s.ui_scale*10.0f);
    s.font_sizes[1]=ceiling(s.ui_scale*12.0f);
    s.font_sizes[2]=ceiling(s.ui_scale*15.0f);
    s.font_sizes[3]=ceiling(s.ui_scale*20.0f);
}
void font_heights(State& s,font::FontCache& cache){
    for(unsigned i=0;i<4;++i)s.line_heights[i]=ceiling(font::find_group(cache,s.font_sizes[i],false)->vertical.ascender);
}
}
