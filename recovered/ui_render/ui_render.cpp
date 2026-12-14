#include "ui_render.hpp"
#include <cstring>
#include <smmintrin.h>
namespace neptune::ui {
namespace {
float nearest(float value){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(value),8));}
std::int64_t difference(std::int64_t a,std::int64_t b){const auto bits=static_cast<std::uint64_t>(a)-static_cast<std::uint64_t>(b);std::int64_t n;std::memcpy(&n,&bits,8);return n;}
}
void panel(Panel& panel,Point origin,const Theme& theme,const Drawing& draw){
    auto& n=panel.node;n.origin=origin;
    float x=n.position.x+n.origin.x,y=n.origin.y+n.position.y;
    Point lo{x+0.0f,y+0.0f},hi{(x+n.size.x)-0.0f,(y+n.size.y)-0.0f};
    draw.rectangle(draw.user,&lo,&hi,theme.colors[0],0.0f,0);
    x=n.position.x+n.origin.x;y=n.origin.y+n.position.y;
    hi={(x+n.size.x)-1.0f,(y+n.size.y)-1.0f};
    lo={x+1.0f,theme.line_height*1.4f+1.0f+y};
    draw.rectangle(draw.user,&lo,&hi,theme.colors[1],0.0f,0);
    if(panel.label[0]){
        // Preserve the instruction grouping, not the decompiler's reassociation.
        const Point at{nearest((n.size.x-panel.title_width)*0.5f)+(n.position.x+n.origin.x),(theme.line_height*1.4f-panel.title_height)*0.5f+((n.position.y+n.origin.y)+1.0f)};
        draw.text(draw.user,&at,theme.colors[1],panel.font_size,panel.label,0x1000);
    }
}
void checkbox(Checkbox& box,Point origin,const Theme& theme,const Drawing& draw){
    auto& n=box.node;const float height=n.size.y;n.origin=origin;
    const float x=n.position.x+n.origin.x,y=n.position.y+n.origin.y;
    Point lo{x,y},hi{x+height,y+height};draw.outline(draw.user,&lo,&hi,0xff55554fu,height*0.2f,0xf0,1.4f);
    if(*box.value){
        const float xx=n.origin.x+n.position.x,h=n.size.y,yy=n.position.y+n.origin.y;
        lo={xx+2.0f,yy+2.0f};hi={(xx+h)-2.0f,(yy+h)-2.0f};draw.rectangle(draw.user,&lo,&hi,theme.colors[0],(h-2.0f)*0.2f,0xf0);
    }
    const Point at{n.origin.x+n.position.x+theme.line_height*1.2f,n.position.y+n.origin.y};
    draw.text(draw.user,&at,theme.colors[2],theme.text_size,box.label,0);
}
void toggle(Toggle& toggle,Point origin,const Theme& theme,const Drawing& draw){
    auto& n=toggle.node;n.origin=origin;
    const Point label{n.position.x+n.origin.x+0.0f,n.position.y+n.origin.y+(theme.line_height-toggle.text_height)*0.501f};
    draw.text(draw.user,&label,theme.colors[2],toggle.font_size,toggle.label,0);
    const auto value=*toggle.value;
    if(toggle.observed!=value){toggle.observed=value;toggle.changed_at=theme.now;}
    const float progress=static_cast<float>(difference(theme.now,toggle.changed_at)/theme.clock_divisor)/200.0f;
    const auto background=(toggle.hovered || toggle.pressed)?theme.colors[4]:theme.colors[5];
    std::uint32_t color;float from,to;
    if(*toggle.value){color=geometry::color_lerp(background,theme.colors[0],progress);to=theme.line_height*0.5f;from=theme.line_height*2.2f-to;}
    else{color=geometry::color_lerp(theme.colors[0],background,progress);from=theme.line_height*0.5f;to=theme.line_height*2.2f-from;}
    float fraction=0.0f;if(0.0f<=progress){fraction=1.0f;if(progress<=1.0f)fraction=progress;}
    const float x=n.position.x+n.origin.x,y=n.position.y+n.origin.y;
    const Point lo{(n.size.x-theme.line_height*2.2f)+x,y+0.0f},hi{x+n.size.x,y+theme.line_height};
    draw.rectangle(draw.user,&lo,&hi,color,theme.line_height*0.5f,0xf0);
    const Point center{(n.position.x+n.origin.x+n.size.x)-((to-from)*fraction+from),n.position.y+n.origin.y+theme.line_height*0.5f};
    draw.circle(draw.user,&center,theme.line_height*0.5f-1.0f,theme.colors[1],0);
}
void release_nodes(Node*& owner,const font::RasterMemory& memory){if(owner){release_nodes(owner->allocation_next,memory);memory.release(memory.user,owner);owner=nullptr;}}
}
