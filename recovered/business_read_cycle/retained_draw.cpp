#include "retained_draw.hpp"
#include "actor_projection.hpp"
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
}
std::uint32_t retained_target_color(const frame_reads::Selection& state){
    if(state.phase&&state.ready)return 0xff3f951d;
    return 0xff4513d7u+(state.ready?0xffbbd327u:0u);
}
bool draw_retained_target(RetainedTargetPosition& target,const RetainedDrawParameters& p,RetainedDrawContext& c){
    if(target.preview_kind<0)return false;
    const auto color=retained_target_color(c.selection);const auto& projection=c.projection;const auto& metrics=projection.metrics;
    target.point[2]=add(target.point[2],p.elevation);draw::Point screen;
    if(!project_unbounded(target.point.data(),screen,projection.camera,projection.projection,metrics))return true;
    draw::op02(c.writer,p.screen_center,screen,color,mul(metrics.height_scale,p.stroke));
    const auto radius=point_screen_size(target.point.data(),180.f,projection.camera,projection.projection);
    const auto kind=target.preview_kind;
    if((static_cast<std::uint8_t>(kind)&0xfdu)==0)
        draw::op09(c.writer,screen,radius,color,0,mul(metrics.height_scale,p.stroke));
    else if(kind!=3)
        draw::op07(c.writer,{sub(screen.x,radius),sub(screen.y,radius)},
                   {add(radius,screen.x),add(screen.y,radius)},color,0.f,0,mul(metrics.height_scale,p.stroke));
    switch(kind){
    case 0:c.state.label=c.language?u"[Enemy]":u"[敌人]";break;
    case 1:c.state.label=c.language?u"[Vehicle]":u"[载具]";break;
    case 2:c.state.label=c.language?u"[Shared]":u"[共享]";break;
    case 3:c.state.label=c.language?u"[Ping]":u"[标点]";screen.y=add(screen.y,mul(metrics.height_scale,7.f));break;
    }
    screen.y=add(screen.y,add(mul(metrics.height_scale,p.text_gap),radius));
    draw::formatted_text(c.writer,screen,color,0xff222222,0,metrics.line_heights[2],0x1200,c.state.label,nullptr);
    return true;
}
}
