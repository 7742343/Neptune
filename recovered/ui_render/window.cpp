#include "ui_render.hpp"
#include "../graphics_math/trig.hpp"
#include <cstring>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace neptune::ui {
namespace {
std::size_t length(const char16_t* text){auto* e=text;while(*e)++e;return static_cast<std::size_t>(e-text);}
}
Synchronization windows_synchronization(void* section) noexcept {return {section,[](void* p){EnterCriticalSection(static_cast<CRITICAL_SECTION*>(p));},[](void* p){LeaveCriticalSection(static_cast<CRITICAL_SECTION*>(p));}};}
void set_status(WindowStatus& s,const char16_t* text,std::uint64_t units){
    if(units>255)units=255;
    std::memcpy(s.primary,text,static_cast<std::size_t>(units*2));s.primary[units]=0;
    std::uint64_t bytes=units*2;
    for(std::uint64_t i=0;s.primary[i];++i){if(s.primary[i]==u'\n'){if(i&&s.primary[i-1]==u'\r')--i;bytes=i*2;break;}}
    s.primary_bytes=static_cast<std::uint32_t>(bytes+2);s.primary_enabled=1;
}
void status_line(Window& v,const char16_t* text,std::uint32_t bytes,const Theme& t,const Drawing& d){
    const auto& n=v.node;
    const float radius=t.line_height*0.5f,x=(t.row_height*0.5f+2.0f)+(n.position.x+n.origin.x),y=(n.size.y-(t.row_height+1.0f)*0.5f)+(n.origin.y+n.position.y);
    Point center{x,y};d.circle_outline(d.user,&center,radius,t.colors[1],0,1.6f);
    float angle=static_cast<float>(static_cast<std::uint32_t>(t.now/t.clock_divisor)&0x1fff)/100.0f;
    const float dot_radius=radius-0.8f;
    center={dot_radius*graphics_math::cosine(angle)+x,dot_radius*graphics_math::sine(angle)+y};d.circle(d.user,&center,3.0f,t.colors[0],0);
    angle+=0.4398229718208313f;
    center={dot_radius*graphics_math::cosine(angle)+x,dot_radius*graphics_math::sine(angle)+y};d.circle(d.user,&center,3.0f,t.colors[0],0);
    const Point at{n.position.x+n.origin.x+t.row_height+2.0f,(((n.size.y-t.row_height)+(t.row_height-t.line_height)*0.501f)-1.0f)+(n.origin.y+n.position.y)};d.text_n(d.user,&at,t.colors[1],t.text_size,text,static_cast<std::int32_t>(bytes),0);
}
void window(Window& v,Point origin,const Theme& t,const Drawing& d,WindowStatus& status,const Synchronization& sync){
    auto& n=v.node;n.origin=origin;
    float x=n.position.x+n.origin.x,y=n.position.y+n.origin.y,right=x+n.size.x,bottom=y+n.size.y;
    Point lo{x,y},hi{right,bottom};d.rectangle(d.user,&lo,&hi,t.colors[0],0,0);
    x+=2.0f;lo={x,y+t.row_height+2.0f};hi={right-2.0f,bottom-(t.row_height+2.0f)};d.rectangle(d.user,&lo,&hi,t.colors[1],0,0);
    Point at{x,(t.row_height-t.line_height)*0.501f+y};d.text(d.user,&at,t.colors[1],t.text_size,v.label,0);
    const auto close_color=(v.close_hover||v.close_pressed)?t.colors[3]:t.colors[0];
    const float cx=v.close_position.x+n.origin.x,cy=v.close_position.y+n.origin.y;
    at={cx,cy};d.circle(d.user,&at,v.close_radius,t.colors[1],0);
    const float radius=v.close_radius-2.6f,dx=radius*graphics_math::cosine(0.7853981852531433f),dy=radius*graphics_math::sine(0.7853981852531433f);
    const float x0=cx+dx,x1=cx-dx,top=(cy-dy)-0.5f,low=(dy+cy)-0.5f;
    Point cross[4]={{x0-0.5f,top},{(x0-0.5f)+1.0f,top+1.0f},{(x1-0.5f)+1.0f,low+1.0f},{x1-0.5f,low}};d.quad(d.user,cross,close_color);
    cross[0]={x1+0.5f,top};cross[1]={x0+0.5f,low};cross[2]={(x0+0.5f)-1.0f,low+1.0f};cross[3]={(x1+0.5f)-1.0f,top+1.0f};d.quad(d.user,cross,close_color);
    const float mx=v.minimize_position.x+n.origin.x,my=v.minimize_position.y+n.origin.y;at={mx,my};d.circle(d.user,&at,v.minimize_radius,t.colors[1],0);
    const float horizontal=v.close_radius-3.0f,mtop=(my-0.0f)-0.75f,mbottom=(my+0.0f)-0.75f;
    Point minus[4]={{horizontal+mx,mtop},{(horizontal+mx)+0.0f,mtop+1.5f},{(mx-horizontal)+0.0f,mbottom+1.5f},{mx-horizontal,mbottom}};d.quad(d.user,minus,(v.minimize_hover||v.minimize_pressed)?t.colors[3]:t.colors[0]);
    if(status.displayed_generation!=status.current_generation){
        sync.enter(sync.user);
        if(status.displayed_generation!=status.current_generation){
            status.displayed_generation=status.current_generation;
            if(status.primary_enabled){const auto text=status.translations?status.translations[t.preset_index]:nullptr;if(text)set_status(status,text,length(text));else status.primary_enabled=0;}
        }
        sync.leave(sync.user);
    }
    if(status.primary_enabled){sync.enter(sync.user);status_line(v,status.primary,status.primary_bytes,t,d);sync.leave(sync.user);}
    else if(status.secondary_enabled){status_line(v,status.secondary,status.secondary_bytes,t,d);}
}
void render(Node* node,Point origin,const Theme& theme,const Drawing& drawing,WindowStatus& status,const Synchronization& sync){
    for(;node;node=node->next){
        if(!node->visible)continue;
        switch(node->kind){
        case 0:window(*reinterpret_cast<Window*>(node),origin,theme,drawing,status,sync);break;
        case 1:help(*reinterpret_cast<Help*>(node),origin,theme,drawing);break;
        case 2:panel(*reinterpret_cast<Panel*>(node),origin,theme,drawing);break;
        case 4:tabs(*reinterpret_cast<Tabs*>(node),origin,theme,drawing);break;
        case 5:label(*reinterpret_cast<Label*>(node),origin,theme,drawing);break;
        case 6:checkbox(*reinterpret_cast<Checkbox*>(node),origin,theme,drawing);break;
        case 7:toggle(*reinterpret_cast<Toggle*>(node),origin,theme,drawing);break;
        case 8:radio(*reinterpret_cast<Radio*>(node),origin,theme,drawing);break;
        case 9:slider(*reinterpret_cast<Slider*>(node),origin,theme,drawing);break;
        case 10:button(*reinterpret_cast<Button*>(node),origin,theme,drawing);break;
        case 11:input(*reinterpret_cast<Input*>(node),origin,theme,drawing);break;
        case 12:dropdown(*reinterpret_cast<Dropdown*>(node),origin,theme,drawing);break;
        case 13:key_bind(*reinterpret_cast<KeyBind*>(node),origin,theme,drawing);break;
        case 14:color_select(*reinterpret_cast<ColorSelect*>(node),origin,theme,drawing);break;
        case 15:stepper(*reinterpret_cast<Stepper*>(node),origin,theme,drawing);break;
        }
        render(node->children,{origin.x+node->position.x,origin.y+node->position.y},theme,drawing,status,sync);
    }
}
}
