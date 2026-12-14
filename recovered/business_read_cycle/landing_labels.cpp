#include "landing_labels.hpp"
#include "../draw_commands/formatted_text.hpp"
#include "../text_format/text_format.hpp"
#include "../graphics_math/trig.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float rounded(float a){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(a),8));}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
std::uint64_t number(float value){return std::bit_cast<std::uint64_t>(static_cast<double>(value));}
}
void draw_landing_labels(LandingLabels& labels,const LandingChart& chart,const LandingSolution& solution,
    const LandingCandidates& candidates,frame_reads::Selection& selection,std::int8_t retained_kind,
    std::uint32_t language,std::uint32_t target_color,const render_metrics::State& m,
    const LandingLabelParameters& p,font::FontCache& fonts,draw::Writer& writer){
    std::array<std::uint8_t,5> enabled{};std::array<std::uint32_t,5> colors{};
    for(auto& line:labels.lines)line[0]=0;
    const auto format=[&](unsigned i,const char16_t* cn,const char16_t* en,std::uint64_t argument=0){
        text::format(labels.lines[i].data(),language?en:cn,&argument);
    };
    const auto time=[&](){format(2,u"时间  %0.1f s",u"Time  %0.1f s",number(solution.time));enabled[2]=1;colors[2]=target_color;};
    if(candidates.selected>=0){const auto i=static_cast<unsigned>(candidates.selected);
        if(candidates.viable[i]){
            auto scale=graphics_math::sine(mul(mul(solution.pitch,p.two),p.radians));
            const auto hit=_mm_cvttss_si32(_mm_set_ss(rounded(mul(candidates.coverage,p.percent))));
            format(0,u"命中率  %d/100",u"Hit  %d/100",static_cast<std::uint32_t>(hit));enabled[0]=1;colors[0]=0xff3f951d;
            scale=div(div(mul(scale,std::bit_cast<float>(0x4c82d818u)),980.f),p.percent);
            format(1,u"刻度  %0.f M",u"Scale  %0.f M",number(rounded(scale)));enabled[1]=1;colors[1]=target_color;
            time();
            if(selection.phase&&selection.ready){format(3,u"● 角度就位, 开火 !",u"● Good, Fire !");enabled[3]=1;colors[3]=0;}
        }else{
            if(candidates.occluded[i]){format(0,u"爆炸被障碍遮挡",u"Blast Occluded");colors[0]=0xff7b7877;}
            else{format(0,u"落点偏离  %.1f m",u"Off  %.1f m",number(div(candidates.distance[i],p.percent)));colors[0]=0xff00e6fe;}
            enabled[0]=1;time();selection.phase=0;selection.ready=0;
        }
    }else{
        bool valid=false;for(const auto v:candidates.valid)if(v){valid=true;break;}
        if(valid)format(0,u"全部方向被遮挡",u"All Blocked");else format(0,u"无法命中",u"Can Not Hit");
        enabled[0]=1;colors[0]=0xff4513d7;selection.phase=0;selection.ready=0;
    }
    if(retained_kind>=0){format(4,u"Q / E  切换目标",u"Q / E  Switch Target");enabled[4]=1;colors[4]=0xffe5f2f1;}
    float width=0;std::int32_t last=-1;
    for(unsigned i=0;i<5;++i)if(enabled[i]){
        const auto value=font::measure_text(fonts,m.line_heights[3],labels.lines[i].data(),0,nullptr,true);
        width=_mm_cvtss_f32(_mm_max_ss(_mm_set_ss(value),_mm_set_ss(width)));last=static_cast<std::int32_t>(i);
    }
    if(last<0)return;
    const auto height=m.line_heights[3],horizontal=add(mul(height,p.horizontal_padding),mul(width,p.half));
    const auto vertical=mul(height,p.vertical_padding),inset=mul(m.height_scale,p.maximum_radius);
    const draw::Point first{sub(chart.text.x,horizontal),sub(chart.text.y,vertical)};
    const draw::Point end{add(chart.text.x,horizontal),add(add(add(mul(integer(last),chart.line_step),chart.text.y),height),vertical)};
    draw::op08(writer,first,end,0xffe5f2f1,0,0);
    draw::op08(writer,{add(first.x,inset),add(first.y,inset)},{sub(end.x,inset),sub(end.y,inset)},0xff222222,0,0);
    for(std::int32_t i=0;i<=last;++i)if(enabled[static_cast<unsigned>(i)]){
        draw::formatted_text(writer,{chart.text.x,add(mul(integer(i),chart.line_step),chart.text.y)},
            colors[static_cast<unsigned>(i)],0xff222222,0,height,0x1200,labels.lines[static_cast<unsigned>(i)].data(),nullptr);
    }
}
}
