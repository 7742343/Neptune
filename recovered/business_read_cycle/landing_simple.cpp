#include "landing_simple.hpp"
#include "post_primary.hpp"
#include "../draw_commands/formatted_text.hpp"
#include "../graphics_math/trig.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
bool gt(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b));}
void candidate(void* user,float pitch,float time){keep_landing_solution(*static_cast<LandingSolution*>(user),pitch,time);}
}
void draw_simple_landing(LandingPoint& point,std::uint32_t color,const LandingSimpleParameters& p,LandingSimpleContext& c){
    const auto x=sub(point[0],p.origin[0]),y=sub(point[1],p.origin[1]),z=sub(point[2],p.origin[2]);
    const auto length=root(add(add(mul(y,y),mul(x,x)),mul(z,z)));
    point={add(point[0],mul(div(x,length),60.f)),add(point[1],mul(div(y,length),60.f)),add(point[2],mul(div(z,length),60.f))};
    auto& solution=c.solution;
    launch_candidates(p.origin,point,f(0x46016a0c),980.f,solution.yaw,{&solution,candidate});
    const auto& view=c.projection;const auto& metrics=view.metrics;const auto font=metrics.line_heights[3];
    const auto text=[&](const draw::Point& position,std::uint32_t value,const char16_t* cn,const char16_t* en,const std::uint64_t* argument=nullptr){
        c.label=c.language?en:cn;draw::formatted_text(c.writer,position,value,0xff222222,0,font,0x1200,c.label,argument);
    };
    if(solution.pitch==0.f){
        text({metrics.half_width,mul(metrics.half_height,p.text_fraction)},0xff4513d7,u"无法命中!",u"Can Not Hit!");
        c.selection.phase=0;c.selection.ready=0;return;
    }
    draw::Point screen;
    if(project_unbounded(point.data(),screen,view.camera,view.projection,metrics)){
        const auto span=mul(metrics.height_scale,p.cross_radius),stroke=mul(metrics.height_scale,p.two);
        draw::op02(c.writer,{sub(screen.x,span),sub(screen.y,0.f)},{add(screen.x,span),add(screen.y,0.f)},0xffe5f2f1,stroke);
        draw::op02(c.writer,{sub(screen.x,0.f),sub(screen.y,span)},{add(screen.x,0.f),add(screen.y,span)},0xffe5f2f1,stroke);
    }
    auto pitch=_mm_cvtss_f32(_mm_round_ps(_mm_set_ss(solution.pitch),9));const auto fraction=sub(solution.pitch,pitch);
    if(!gt(p.quarter,fraction))pitch=add(pitch,gt(fraction,.75f)?p.one:p.half);
    solution.pitch=pitch;
    const auto first_y=mul(metrics.half_height,p.text_fraction);
    const auto time=std::bit_cast<std::uint64_t>(static_cast<double>(solution.time));
    text({metrics.half_width,first_y},color,u"时间:%0.1f秒",u"Time:%0.1fs",&time);
    const auto second_y=add(mul(metrics.half_height,p.text_fraction),font);
    const auto sine=graphics_math::sine(mul(mul(solution.pitch,p.two),p.radians));
    const auto distance=div(div(mul(sine,f(0x4c82d818)),980.f),p.percent);
    const auto scale=std::bit_cast<std::uint64_t>(static_cast<double>(_mm_cvtss_f32(_mm_round_ps(_mm_set_ss(distance),8))));
    text({metrics.half_width,second_y},color,u"应调整刻度:%0.fM",u"Ideal Adjust:%0.fM",&scale);
    if(c.selection.phase&&c.selection.ready)
        text({metrics.half_width,add(mul(font,p.two),mul(metrics.half_height,p.text_fraction))},color,
            u"方向角和俯仰角均正确,请射击!",u"Good Yaw And Pitch,Shot!");
}
}
