#include "ui_render.hpp"
#include <cstring>
#include <smmintrin.h>
namespace neptune::ui {
namespace {
float down(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),9));}
float up(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),10));}
std::int32_t truncate(float x){return _mm_cvttss_si32(_mm_set_ss(x));}
std::int32_t subtract(std::int32_t a,std::int32_t b){auto bits=static_cast<std::uint32_t>(a)-static_cast<std::uint32_t>(b);std::int32_t out;std::memcpy(&out,&bits,4);return out;}
}
void radio(Radio& v,Point origin,const Theme& t,const Drawing& d){
    auto& n=v.node;n.origin=origin;
    Point at{n.position.x+n.origin.x,(t.line_height-v.text_height)*0.501f+(n.origin.y+n.position.y)};d.text(d.user,&at,t.colors[2],v.font_size,v.label,0);
    const float half=t.line_height*0.5f,offset=t.line_height*1.2f*0.5f;
    const auto draw_option=[&](Point center,Point label,const char16_t* text,std::int16_t value){d.circle_outline(d.user,&center,half,0xff55554fu,0,1.3f);if(*v.value==value)d.circle(d.user,&center,t.line_height*0.8f*0.5f,t.colors[0],0);d.text(d.user,&label,t.colors[2],t.text_size,text,0);};
    const float x=n.position.x+n.origin.x,y=n.position.y+n.origin.y;
    draw_option({offset+x,y+t.row_height+half},{x+t.line_height*1.2f,y+t.row_height},v.first,0);
    if(!v.horizontal){
        draw_option({offset+(n.origin.x+n.position.x),y+t.row_height*2.0f+half},{x+t.line_height*1.2f,y+t.row_height*2.0f},v.second,1);
        if(!v.third)return;
        draw_option({x+offset,y+t.row_height*3.0f+half},{x+t.line_height*1.2f,y+t.row_height*3.0f},v.third,2);return;
    }
    if(!v.third){draw_option({((x+n.size.x)-v.second_width)-offset,y+t.row_height+half},{(x+n.size.x)-v.second_width,y+t.row_height},v.second,1);return;}
    const float second_offset=(t.line_height*1.2f+v.second_width)*0.5f;
    draw_option({((n.origin.x+n.position.x+n.size.x*0.5f)-second_offset)+offset,y+t.row_height+half},{((x+n.size.x*0.5f)-second_offset)+t.line_height*1.2f,y+t.row_height},v.second,1);
    draw_option({((x+n.size.x)-v.third_width)-offset,y+t.row_height+half},{(x+n.size.x)-v.third_width,y+t.row_height},v.third,2);
}
void tabs(Tabs& v,Point origin,const Theme& t,const Drawing& d){
    auto& n=v.node;n.origin=origin;
    float x=n.origin.x+n.position.x,y=n.origin.y+n.position.y;
    Point lo{x,y},hi{x+n.size.x,y+n.size.y};d.rectangle(d.user,&lo,&hi,t.colors[0],0,0);
    x=n.position.x+n.origin.x;y=n.origin.y+n.position.y;
    lo={x+2.0f,y+2.0f};hi={(n.size.x-2.0f)+x,y+v.header_bottom};d.rectangle(d.user,&lo,&hi,t.colors[1],0,0);
    x=n.origin.x+n.position.x;y=n.origin.y+n.position.y;
    lo={x+1.0f,v.header_bottom+2.0f+y};hi={(x+n.size.x)-1.0f,(y+n.size.y)-1.0f};d.rectangle(d.user,&lo,&hi,t.colors[1],0,0);
    for(std::int32_t i=0;i<v.count-1;++i){
        x=n.position.x+n.origin.x;y=n.origin.y+n.position.y;
        lo={x+v.end[i].x,y+v.begin[i].y};hi={x+v.end[i].x,y+v.end[i].y};d.line(d.user,&lo,&hi,t.colors[0],1.0f);
        x=n.position.x+n.origin.x;y=n.origin.y+n.position.y;
        lo={v.end[i].x+1.0f+x,y+v.begin[i].y};hi={x+v.end[i].x+1.0f,y+v.end[i].y+0.0f};d.line(d.user,&lo,&hi,t.colors[0],1.0f);
    }
    for(std::int32_t i=0;i<v.count;++i){
        if(i==v.selected||i==v.pressed||i==v.hovered){x=n.position.x+n.origin.x;y=n.origin.y+n.position.y;lo={x+v.begin[i].x,y+v.begin[i].y};hi={x+v.end[i].x,y+v.end[i].y};d.rectangle(d.user,&lo,&hi,i==v.selected?t.colors[0]:t.colors[3],0,0);}
        float size=t.text_size,height=t.line_height;const auto label=v.pages[i]->label;const auto width=d.measure(d.user,size,label,0);const auto available=n.size.x/static_cast<float>(v.count)-t.line_height*0.4f;
        if(available<width){const auto scaled=down(((available*size)/width)*4.0f)*0.25f;size=6.0f;if(6.0f<=scaled)size=scaled;height=up(d.font_height(d.user,size));}
        const Point at{n.position.x+n.origin.x+v.caption[i].x+0.0f,n.origin.y+n.position.y+v.caption[i].y+(t.line_height-height)*0.501f};d.text(d.user,&at,i==v.selected?t.colors[1]:t.colors[2],size,label,0x1000);
    }
}
void popup_layout(Point position,float width,std::int32_t count,std::int16_t& rows,std::int16_t& columns,std::int16_t& last_rows,const Theme& t){
    rows=1;columns=1;last_rows=0;
    if(count<1||!(0.0f<width))return;
    auto max_rows=truncate(down((static_cast<float>(subtract(t.viewport[3],t.viewport[1]))-position.y)/t.row_height));if(max_rows<1)max_rows=1;
    if(max_rows<count){
        auto cols=truncate(down((static_cast<float>(subtract(t.viewport[2],t.viewport[0]))-position.x)/width));if(cols<1)cols=1;
        const auto minimum=max_rows<5?5:max_rows;const auto needed=(count-1+minimum)/minimum;if(needed<=cols)cols=needed;
        const auto per_column=(static_cast<std::int64_t>(count)-1+cols)/cols;
        if(per_column<=max_rows){rows=static_cast<std::int16_t>(per_column);last_rows=rows;columns=static_cast<std::int16_t>(cols);return;}
        if(cols!=1){rows=static_cast<std::int16_t>(max_rows);columns=static_cast<std::int16_t>(cols);last_rows=static_cast<std::int16_t>(((cols-max_rows)-2+count)/(cols-1));return;}
    }
    rows=static_cast<std::int16_t>(count);columns=1;last_rows=0;
}
void dropdown(Dropdown& v,Point origin,const Theme& t,const Drawing& d){
    auto& n=v.node;n.origin=origin;
    Point at{n.position.x+n.origin.x+0.0f,(t.line_height-v.text_height)*0.501f+(n.position.y+n.origin.y)};d.text(d.user,&at,v.highlight?t.colors[0]:t.colors[2],v.font_size,v.label,0);
    const bool active=v.hovered||v.pressed;const Point lo{n.origin.x+v.begin.x,n.origin.y+v.begin.y},hi{n.origin.x+v.end.x,n.origin.y+v.end.y};d.rectangle(d.user,&lo,&hi,active?t.colors[4]:t.colors[5],0,0);
    const float half_width=(t.line_height*0.5f)/1.6f,half_height=(t.line_height*0.5f)/2.5f;
    const float x=(n.size.x-(half_width+half_width))+(n.position.x+n.origin.x),y=(t.row_height*0.5f+v.caption_offset)+(n.position.y+n.origin.y);
    Point arrow[3];if(v.opening||v.pending){arrow[0]={x+0.0f,y-half_height};arrow[1]={x+half_width,y+half_height};arrow[2]={x-half_width,y+half_height};}else{arrow[0]={x-half_width,y-half_height};arrow[1]={x+half_width,y-half_height};arrow[2]={x+0.0f,y+half_height};}
    const auto ink=0xff222222u+(active?0xc3d0cfu:0u);d.triangle(d.user,arrow,ink);
    if(*v.count<=0)return;
    if(*v.value>=*v.count)*v.value=static_cast<std::int16_t>(*v.count-1);else if(*v.value<0)*v.value=0;
    const auto text=v.options[*v.value];float size=t.text_size,height=t.line_height;const auto width=d.measure(d.user,size,text,0);const auto available=(v.width-t.line_height*0.4f)-half_width*3.0f;
    if(available<width){const auto scaled=down(((available*size)/width)*4.0f)*0.25f;size=6.0f;if(6.0f<=scaled)size=scaled;height=up(d.font_height(d.user,size));}
    at={v.begin.x+n.origin.x+t.line_height*0.2f,(t.row_height-height)*0.501f+(v.begin.y+n.origin.y)};d.text(d.user,&at,ink,size,text,0);
    auto popup=[&](Popup& p,std::int16_t selected){p.position={v.begin.x+n.origin.x+0.0f,v.begin.y+n.origin.y+t.row_height};popup_layout(p.position,v.width,*v.count,p.rows,p.columns,p.last_rows,t);p.width=v.width;p.options=v.options;p.count=v.count;p.selected=selected;};
    if(v.pending)popup(v.owner->pressed_popup,v.pressed_index);
    if(v.opening)popup(v.owner->hovered_popup,v.hovered_index);
}
}
