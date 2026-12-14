#include "ui_render.hpp"
#include "key_names.hpp"
#include <cstring>
#include <smmintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
namespace neptune::ui {
namespace {
float down(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),9));}
float up(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),10));}
float nearest(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),8));}
std::int64_t sum(std::int64_t a,std::int64_t b){auto bits=static_cast<std::uint64_t>(a)+static_cast<std::uint64_t>(b);std::int64_t out;std::memcpy(&out,&bits,8);return out;}
std::size_t length(const char16_t* text){auto* e=text;while(*e)++e;return static_cast<std::size_t>(e-text);}
const char16_t* atomic_text(const char16_t** p){
#if defined(_MSC_VER)
    return reinterpret_cast<const char16_t*>(_InterlockedCompareExchange64(reinterpret_cast<volatile long long*>(p),0,0));
#else
    const char16_t* expected=nullptr;__atomic_compare_exchange_n(p,&expected,static_cast<const char16_t*>(nullptr),false,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);return expected;
#endif
}
}
float measure_button_lines(const char16_t* text,float size,std::int32_t* count,const Drawing& d){
    std::int32_t lines=0;float width=0.0f;const auto* end=text+length(text);const auto* first=text;
    for(auto* at=text;at<=end;++at){
        if(*at==u'\n'||*at==0){
            if(*at==u'\n'||first<at||lines==0){
                ++lines;
                if(first<at){const auto measured=d.measure(d.user,size,first,static_cast<std::uint64_t>(at-first));if(width<measured)width=measured;}
            }
            first=at+1;
        }
    }
    if(lines>2){d.fail_fast(d.user,7);}
    if(count)*count=lines;
    return width;
}
void button(Button& v,Point origin,const Theme& t,const Drawing& d){
    auto& n=v.node;n.origin=origin;const float x=n.origin.x+n.position.x,y=n.position.y+n.origin.y;
    const Point lo{x,y},hi{x+n.size.x,y+n.size.y};d.rectangle(d.user,&lo,&hi,(v.hovered||v.pressed)?t.colors[3]:t.colors[0],t.line_height*0.5f,0xf0);
    auto* dynamic=v.dynamic;auto text=v.label;
    if(dynamic){if(v.indexed)dynamic+=t.preset_index;if(dynamic){const auto replacement=atomic_text(dynamic);if(replacement)text=replacement;}}
    std::int32_t count=0;const auto width=measure_button_lines(text,v.font_size,&count,d);float size=v.font_size,height=v.text_height;
    if(dynamic){
        const float available=(n.size.x-t.line_height*0.4f)-v.right_padding;
        if(available<width){const auto scaled=down(((size*available)/width)*4.0f)*0.25f;size=6.0f;if(6.0f<=scaled)size=scaled;}
        if(count>1){float maximum=6.0f;if(6.0f<=t.text_size-2.0f)maximum=t.text_size-2.0f;if(maximum<=size)size=maximum;}
        if(size!=v.font_size)height=up(d.font_height(d.user,size));
    }
    const float center=nearest((n.size.x-v.right_padding)*0.5f);float gap=1.0f;const float computed=down(height*0.125f);if(1.0f<=computed)gap=computed;
    if(count>1 && n.size.y<gap*static_cast<float>(count-1)+static_cast<float>(count)*height){const auto value=(n.size.y-static_cast<float>(count)*height)/static_cast<float>(count-1);gap=0.0f;if(0.0f<=value)gap=value;}
    const float top=nearest((n.size.y-(static_cast<float>(count-1)*gap+static_cast<float>(count)*height))*0.5f);
    const auto* end=text+length(text);auto* first=text;std::int32_t line=0;
    for(auto* at=text;at<=end;++at){
        if(*at==u'\n'||!*at){
            if(first<at){const Point p{n.position.x+n.origin.x+center,n.position.y+n.origin.y+top+(gap+height)*static_cast<float>(line)};d.text_n(d.user,&p,t.colors[1],size,first,static_cast<std::int32_t>((at-first)*2+2),0x1000);}
            if(!*at)return;
            first=at+1;++line;
        }
    }
}
void input(Input& v,Point origin,const Theme& t,const Drawing& d){
    auto& n=v.node;n.origin=origin;
    Point at{n.position.x+n.origin.x+0.0f,(t.line_height-v.text_height)*0.501f+(n.position.y+n.origin.y)};d.text(d.user,&at,t.colors[2],v.font_size,v.label,0);
    const float x=n.origin.x+n.position.x,y=n.origin.y+n.position.y,extra=(t.row_height-t.line_height)*0.5f;
    const Point lo{((n.size.x-v.width)+x)-0.0f,(y+0.0f)-extra},hi{x+n.size.x,extra+t.line_height+y};d.rectangle(d.user,&lo,&hi,(v.hovered||v.pressed)?t.colors[4]:t.colors[5],0,0);
    const auto units=length(v.value);char16_t hidden[64];const char16_t* visible=v.value;
    if(v.masked){for(std::size_t i=0;i<units;++i)hidden[i]=u'*';hidden[units]=0;visible=hidden;}
    float size=t.text_size,height=t.line_height;float width=d.measure(d.user,size,visible,0);const auto available=v.width-t.line_height*0.4f;
    if(available<width){const auto scaled=down(((available*size)/width)*4.0f)*0.25f;size=6.0f;if(6.0f<=scaled)size=scaled;height=up(d.font_height(d.user,size));width=d.measure(d.user,size,visible,0);}
    const auto color=v.validate(v.value)?0xff222222u:t.colors[0];
    at={n.position.x+n.origin.x+(n.size.x-v.width)+t.line_height*0.2f,n.position.y+n.origin.y+(t.line_height-height)*0.501f+0.0f};
    d.text_n(d.user,&at,color,size,visible,static_cast<std::int32_t>(units*2+2),0);
    if((v.focused||v.editing) && sum(v.blink_offset,t.now)%10000000<5000000){
        at={n.position.x+n.origin.x+(n.size.x-v.width)+(t.line_height*0.2f+width),n.position.y+n.origin.y+(t.line_height-height)*0.501f+0.0f};d.text_n(d.user,&at,0xff222222u,size,u"|",4,0);
    }
}
void key_bind(KeyBind& v,Point origin,const Theme& t,const Drawing& d){
    auto& n=v.node;n.origin=origin;
    Point at{n.position.x+n.origin.x+0.0f,(t.line_height-v.text_height)*0.501f+(n.origin.y+n.position.y)};d.text(d.user,&at,t.colors[2],v.font_size,v.label,0);
    const float extra=(t.row_height-t.line_height)*0.5f,x=n.origin.x+n.position.x,y=n.origin.y+n.position.y;
    const Point lo{(n.size.x-t.line_height*4.8f)+x,y-extra},hi{x+n.size.x,((extra+t.line_height)-1.0f)+y};d.rectangle(d.user,&lo,&hi,(v.hovered||v.pressed)?t.colors[3]:t.colors[0],t.line_height*0.5f,0xf0);
    const auto text=(v.capturing||v.pending)?u"-":key_name(static_cast<std::uint32_t>(static_cast<std::int32_t>(*v.value)));
    at={(n.size.x-t.line_height*2.4f)+(n.origin.x+n.position.x),n.origin.y+n.position.y+0.0f};d.text(d.user,&at,t.colors[1],t.text_size,text,0x1000);
}
void color_select(ColorSelect& v,Point origin,const Theme& t,const Drawing& d){
    auto& n=v.node;n.origin=origin;
    Point at{n.position.x+n.origin.x+0.0f,(t.line_height-v.text_height)*0.501f+(n.position.y+n.origin.y)};d.text(d.user,&at,t.colors[2],v.font_size,v.label,0);
    const float x=n.position.x+n.origin.x,y=n.position.y+n.origin.y;
    const float left=(n.size.x-t.line_height*2.2f)+x,right=n.size.x+x,top=y+0.0f,bottom=y+t.line_height;
    Point lo{left,top},hi{right,bottom};float border;
    if(!v.hovered&&!v.pressed){
        d.rectangle(d.user,&lo,&hi,t.colors[0],0,0);lo={left+1.0f,top+1.0f};hi={right-1.0f,bottom-1.0f};d.rectangle(d.user,&lo,&hi,t.colors[1],0,0);border=2.0f;
    }else{d.rectangle(d.user,&lo,&hi,t.colors[3],0,0);border=1.0f;}
    const auto packed=*v.value;
    const std::uint32_t red=((packed>>11)&31u)*255u/31u,green=((packed>>5)&63u)*255u/63u,blue=(packed&31u)*255u/31u;
    lo={left+border,top+border};hi={right-border,bottom-border};d.rectangle(d.user,&lo,&hi,0xff000000u|(blue<<16)|(green<<8)|red,0,0);
    const auto& w=v.owner->node;
    v.overflow_x=w.position.x+w.origin.x+w.size.x<(n.size.x-t.line_height*2.2f)+(n.origin.x+n.position.x)+t.line_height*22.0f;
    v.overflow_y=w.position.y+w.origin.y+w.size.y<n.position.y+n.origin.y+t.line_height+t.line_height*10.0f;
    auto place=[&](){Point p{(n.size.x-t.line_height*2.2f)+(n.origin.x+n.position.x),n.position.y+n.origin.y+t.line_height};if(v.overflow_x)p.x-=t.line_height*19.80000114440918f;if(v.overflow_y)p.y-=(t.line_height*10.0f+t.line_height);return p;};
    if(v.pending){v.owner->pressed_color=v.pressed_color;v.owner->pressed_color_position=place();}
    if(v.opening){v.owner->hovered_color=v.hovered_color;v.owner->hovered_color_position=place();}
}
}
