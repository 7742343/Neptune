#include "ui_overlays.hpp"
#include "../ui_interaction/palette.hpp"
#include <cstring>
#include <smmintrin.h>
namespace neptune::ui::overlays {
namespace {
float down(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),9));}
float up(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),10));}
void rect(const Drawing& d,Point lo,Point hi,std::uint32_t color){d.rectangle(d.user,&lo,&hi,color,0,0);}
float measure(void* p,float size,const char16_t* text,std::uint64_t count,float* height){return font::measure_text(*static_cast<GeometryBinding*>(p)->cache,size,text,count,height,false);}
bool present(Point p){std::uint64_t bits;std::memcpy(&bits,&p,8);return bits!=0;}
}
Metrics geometry_metrics(GeometryBinding& b){return {&b,measure};}
void popup(const Popup& p,const Theme& t,const Drawing& d){
    if(!p.options||!p.count||*p.count<=0||p.rows<=0||p.columns<=0)return;
    for(std::int32_t i=0;i<*p.count;++i){
        float y,x;
        if(i<p.rows){y=float(i)*t.row_height+p.position.y;x=0.0f;}
        else{
            if(p.last_rows<1)return;
            const auto offset=i-p.rows;const auto column=static_cast<std::int16_t>(offset/p.last_rows+1);
            if(column>=p.columns)return;
            x=float(column)*p.width;y=float(p.rows-p.last_rows)*t.row_height+p.position.y+float(static_cast<std::int16_t>(offset%p.last_rows))*t.row_height;
        }
        x=p.position.x+x;
        rect(d,{x,y},{x+p.width,y+t.row_height},t.colors[(i&1)?4:5]);
        float height=t.line_height,size=t.text_size;const auto text=p.options[i];const float width=d.measure(d.user,size,text,0),available=p.width-t.line_height*0.4f;
        if(available<width){const auto scaled=down(((available*size)/width)*4.0f)*0.25f;size=6.0f;if(6.0f<=scaled)size=scaled;height=up(d.font_height(d.user,size));}
        const Point at{t.line_height*0.2f+x,(t.row_height-height)*0.501f+y};d.text(d.user,&at,i==p.selected?0xffe5f2f1u:0xff222222u,size,text,0);
    }
}
void palette(std::int32_t selected,Point position,const Theme& t,const Drawing& d){
    if(selected<=-3)return;
    float cell=t.line_height*2.2f,right=cell+position.x,bottom=position.y+t.line_height,top=position.y;
    std::int32_t i=0;
    for(int row=0;row<10;++row){
        float left=position.x;
        for(int col=0;col<10;++col,++i){
            if(i==selected){rect(d,{left,top},{right,bottom},t.colors[3]);rect(d,{left+1.0f,top+1.0f},{right-1.0f,bottom-1.0f},interaction::palette[i]);}
            else{rect(d,{left,top},{right,bottom},t.colors[0]);rect(d,{left+1.0f,top+1.0f},{right-1.0f,bottom-1.0f},t.colors[1]);rect(d,{left+2.0f,top+2.0f},{right-2.0f,bottom-2.0f},interaction::palette[i]);}
            cell=t.line_height*2.2f;right=right+cell;left=cell+left;
        }
        right=cell+position.x;top=top+t.line_height;bottom=bottom+t.line_height;
    }
}
void hint(const Window& window,const char16_t* text,Point mouse,const Theme& t,const Drawing& d,const Metrics& metrics){
    if(!text)return;
    const auto* end=text;while(*end)++end;
    const auto* begin=text;float height=0.0f,width=0.0f;std::int32_t lines=0;
    for(const auto* at=text;at<=end;++at){
        if(*at==u'\n'||!*at){const auto measured=metrics.line(metrics.user,t.text_size,begin,static_cast<std::uint64_t>(at-begin),&height);width=_mm_cvtss_f32(_mm_max_ss(_mm_set_ss(measured),_mm_set_ss(width)));++lines;begin=at+1;}
    }
    const float gap=down(height*0.25f),padding=down(t.line_height*0.5f),twice=padding+padding;
    const float total_width=twice+width,total_height=(float(lines-1)*gap+float(lines)*height)+twice;
    const float default_y=t.row_height+mouse.y;
    float left=t.row_height+mouse.x,top=t.row_height+mouse.y,right=total_width+left,bottom=total_height+top;
    const auto& n=window.node;
    if(n.position.x+n.origin.x+n.size.x<right){right=mouse.x-3.0f;bottom=mouse.y-3.0f;left=right-total_width;top=bottom-total_height;}
    const float window_top=n.position.y+n.origin.y;
    if(window_top+n.size.y<bottom){left=mouse.x+3.0f;top=(-3.0f-total_height)+mouse.y;right=left+total_width;bottom=top+total_height;}
    if(top<window_top){bottom=default_y+total_height;left=(-3.0f-total_width)+mouse.x;right=left+total_width;top=default_y;}
    rect(d,{left-1.0f,top-1.0f},{right+1.0f,bottom+1.0f},0xff222222u);rect(d,{left,top},{right,bottom},t.colors[0]);
    begin=text;std::int32_t line=0;
    for(const auto* at=text;at<=end;++at){
        if(*at==u'\n'||!*at){const Point origin{padding+left,(float(line)*height+(padding+top))+float(line)*gap};d.text_n(d.user,&origin,t.colors[1],t.text_size,begin,static_cast<std::int32_t>(at-begin)*2+2,0);begin=at+1;++line;}
    }
}
void cursor(Point p,bool animated,const Theme& t,const Drawing& d){
    const Point tip{p.x,p.y},corner{p.x+12.0f,p.y+12.0f},middle{p.x+5.0f,p.y+11.0f},tail{p.x+0.0f,p.y+17.0f};
    Point border[4]={{p.x-0.5f,p.y-1.5f},{corner.x+1.5f,corner.y+1.0f},{middle.x+1.0f,middle.y+1.0f},{tail.x-0.5f,tail.y+1.0f}};
    d.quad(d.user,border,t.colors[2]);
    const auto color=!animated||static_cast<std::uint8_t>(t.now/t.clock_divisor)>127?t.colors[1]:t.colors[0];
    const Point inner[4]={tip,corner,middle,tail};d.quad(d.user,inner,color);
}
void post_draw(const Window& w,bool animated,const Theme& t,const Drawing& d,const Metrics& m){
    popup(w.hovered_popup,t,d);popup(w.pressed_popup,t,d);
    palette(static_cast<std::int32_t>(w.hovered_color),w.hovered_color_position,t,d);palette(static_cast<std::int32_t>(w.pressed_color),w.pressed_color_position,t,d);
    hint(w,w.pressed_label,w.pressed_hint,t,d,m);hint(w,w.hovered_label,w.hovered_hint,t,d,m);
    if(present(w.remote_cursor))cursor(w.remote_cursor,animated,t,d);
    if(present(w.local_cursor))cursor(w.local_cursor,animated,t,d);
}
}
