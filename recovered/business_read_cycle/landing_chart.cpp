#include "landing_chart.hpp"
#include "../graphics_math/trig.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
}
void draw_landing_chart(LandingChart& chart,LandingSolution& solution,const LandingCandidates& candidates,
    const render_metrics::State& m,const LandingChartParameters& p,draw::Writer& writer){
    static constexpr std::array<int,6> counts{8,14,16,20,20,22};
    static constexpr std::array<std::uint32_t,6> radii{0x3e4ccccd,0x3ecccccd,0x3f19999a,0x3f59999a,0x3f933333,0x3fc00000};
    constexpr std::uint32_t border=0xffe5f2f1;
    const auto extent=mul(m.half_height,f(0x3e6147ae)),offset=mul(m.half_height,p.offset);
    chart.extent=extent;chart.center={add(offset,m.half_width),add(offset,m.half_height)};
    chart.text={chart.center.x,add(add(mul(extent,p.half),chart.center.y),mul(m.line_heights[3],p.text_gap))};
    chart.line_step=mul(m.line_heights[3],f(0x3f933333));chart.point_radius=mul(extent,f(0x3cb43958));
    const auto radius_scale=mul(extent,f(0x3ee66666));
    for(unsigned i=0;i<6;++i)chart.rings[i]=div(mul(radius_scale,f(radii[i])),p.maximum_radius);
    const auto half=mul(extent,p.half),inset=mul(m.height_scale,p.maximum_radius);
    const draw::Point first{sub(chart.center.x,half),sub(chart.center.y,half)},last{add(half,chart.center.x),add(half,chart.center.y)};
    draw::op08(writer,first,last,border,0,0);
    draw::op08(writer,{add(inset,first.x),add(inset,first.y)},{sub(last.x,inset),sub(last.y,inset)},0xff222222,0,0);
    for(const auto radius:chart.rings)draw::op09(writer,chart.center,radius,0xff404040,0,m.height_scale);
    chart.points[0]=chart.center;unsigned next=1;
    for(unsigned ring=0;ring<6;++ring){
        const auto radius=div(mul(radius_scale,f(radii[ring])),p.maximum_radius);
        const auto step=div(f(0x40c90fdb),integer(counts[ring]));
        for(int i=0;i<counts[ring];++i){const auto angle=mul(integer(i),step);
            const auto x=add(mul(graphics_math::cosine(angle),radius),chart.center.x);
            const auto y=add(mul(graphics_math::sine(angle),radius),chart.center.y);
            chart.points[next++]={x,y};
        }
    }
    for(unsigned i=0;i<101;++i){
        std::uint32_t color;
        if(!candidates.valid[i])color=0xff7b7877;
        else if(candidates.collided[i])color=0xff4513d7;
        else if(candidates.occluded[i])color=0xff2079f4;
        else if(candidates.viable[i]){draw::op0a(writer,chart.points[i],chart.point_radius,0xff3f951d,0);continue;}
        else color=0xff00e6fe;
        draw::op09(writer,chart.points[i],chart.point_radius,color,0,m.height_scale);
    }
    if(candidates.selected>=0){
        const auto i=static_cast<unsigned>(candidates.selected);
        if(i<101){const auto cross=mul(extent,f(0x3da3d70a)),stroke=mul(m.height_scale,p.cross_stroke);
            const auto point=chart.points[i];
            draw::op02(writer,{sub(point.x,cross),sub(point.y,0.f)},{add(cross,point.x),add(point.y,0.f)},border,stroke);
            draw::op02(writer,{sub(point.x,0.f),sub(point.y,cross)},{add(point.x,0.f),add(cross,point.y)},border,stroke);
        }
        solution={candidates.yaw[i],candidates.pitch[i],candidates.time[i]};
    }else if(candidates.valid[0])solution={candidates.yaw[0],candidates.pitch[0],candidates.time[0]};
}
}
