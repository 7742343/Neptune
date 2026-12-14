#include "ui_render.hpp"
#include <cstring>
#include <smmintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
namespace neptune::ui {
namespace {
float down(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),9));}
float up(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),10));}
std::int64_t elapsed(std::int64_t a,std::int64_t b){auto u=static_cast<std::uint64_t>(a)-static_cast<std::uint64_t>(b);std::int64_t v;std::memcpy(&v,&u,8);return v;}
const char16_t* atomic_text(const char16_t** p){
#if defined(_MSC_VER)
    return reinterpret_cast<const char16_t*>(_InterlockedCompareExchange64(reinterpret_cast<volatile long long*>(p),0,0));
#else
    const char16_t* expected=nullptr;__atomic_compare_exchange_n(p,&expected,static_cast<const char16_t*>(nullptr),false,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);return expected;
#endif
}
std::int16_t clamp_value(std::int16_t& v,std::int16_t lo,std::int16_t hi){if(v<lo)v=lo;else if(hi<v)v=hi;return v;}
void decimal(std::int16_t value,char16_t* output){
    std::int32_t n=value;if(n<0){*output++=u'-';n=-n;}
    char16_t reverse[6];unsigned count=0;do{reverse[count++]=static_cast<char16_t>(u'0'+n%10);n/=10;}while(n);
    while(count){*output++=reverse[--count];}*output=0;
}
}
void help(Help& h,Point origin,const Theme& t,const Drawing& d){
    auto& n=h.node;n.origin=origin;
    const bool active=h.hovered||h.pressed;
    const auto color=active?(h.alternate?t.colors[2]:t.colors[0]):(h.alternate?t.colors[1]:0xff55554fu);
    const Point at{n.origin.x+n.position.x,n.position.y+n.origin.y};d.text(d.user,&at,color,t.text_size,u"(?)",0);
    if(h.hovered){h.owner->hovered_hint={n.origin.x+h.hovered_position.x,h.hovered_position.y+n.origin.y};h.owner->hovered_label=h.label;}
    if(h.pressed){h.owner->pressed_hint={n.origin.x+h.pressed_position.x,h.pressed_position.y+n.origin.y};h.owner->pressed_label=h.label;}
}
void label(Label& v,Point origin,const Theme& t,const Drawing& d){
    auto& n=v.node;auto text=v.label;float size=v.font_size,height=v.text_height;n.origin=origin;
    auto* dynamic=v.dynamic;
    if(dynamic){
        if(v.indexed)dynamic+=t.preset_index;
        if(dynamic){
            const auto replacement=atomic_text(dynamic);
            if(replacement){
                const auto width=d.measure(d.user,size,replacement,0);text=replacement;
                if(t.row_height*10.0f<width){
                    const auto scaled=down(((t.row_height*10.0f*size)/width)*4.0f)*0.25f;
                    size=6.0f;if(6.0f<=scaled)size=scaled;
                    height=up(d.font_height(d.user,size));
                }
            }
        }
    }
    const bool highlighted=v.highlight && (reinterpret_cast<std::uintptr_t>(v.highlight)==1 || *v.highlight);
    const Point at{n.origin.x+n.position.x+0.0f,n.position.y+n.origin.y+(t.line_height-height)*0.501f};
    d.text(d.user,&at,highlighted?t.colors[0]:t.colors[2],size,text,0);
}
void slider(Slider& v,Point origin,const Theme& t,const Drawing& d){
    auto& n=v.node;n.origin=origin;
    Point at{n.position.x+n.origin.x+0.0f,(t.line_height-v.text_height)*0.501f+(n.position.y+n.origin.y)};
    d.text(d.user,&at,t.colors[2],v.font_size,v.label,0);
    const auto value=clamp_value(*v.value,v.minimum,v.maximum);char16_t number[32];decimal(value,number);
    const float number_width=d.measure(d.user,t.text_size,number,0),suffix_width=d.measure(d.user,t.text_size,v.suffix,0);
    at={((n.size.x-suffix_width)-t.line_height*0.25f)-number_width+(n.origin.x+n.position.x),n.origin.y+n.position.y+0.0f};
    d.text(d.user,&at,t.colors[2],t.text_size,number,0);
    at={n.origin.x+n.position.x+(n.size.x-suffix_width),n.origin.y+n.position.y+0.0f};d.text(d.user,&at,t.colors[2],t.text_size,v.suffix,0);
    const float x=n.origin.x+n.position.x+0.0f,y=n.origin.y+n.position.y+t.line_height*1.16f,bottom=t.line_height*0.36f+y;
    const Point lo{x,y},hi{x+n.size.x,bottom},fill{((v.displayed-static_cast<float>(v.minimum))*n.size.x)/static_cast<float>(static_cast<int>(v.maximum)-v.minimum)+x,bottom};
    d.rectangle(d.user,&lo,&hi,(v.hovered||v.pressed)?t.colors[4]:t.colors[5],0.0f,0);
    d.rectangle(d.user,&lo,&fill,t.colors[0],0.0f,0);
    float target=static_cast<float>(value);
    if(v.displayed==target){v.from=v.displayed;v.changed_at=t.now;}
    else{const auto ms=elapsed(t.now,v.changed_at)/t.clock_divisor;if(ms<200)target=(target-v.from)*(static_cast<float>(ms)/200.0f)+v.from;v.displayed=target;}
}
void stepper(Stepper& v,Point origin,const Theme& t,const Drawing& d){
    auto& n=v.node;n.origin=origin;const auto value=clamp_value(*v.value,v.minimum,v.maximum);
    Point at{n.origin.x+n.position.x+0.0f,(t.line_height-v.text_height)*0.501f+(n.origin.y+n.position.y)};
    d.text(d.user,&at,t.colors[2],v.font_size,v.label,0);
    float x=n.origin.x+n.position.x,y=n.position.y+n.origin.y;
    Point lo{x+v.left0,y+v.top},hi{x+v.left1,y+v.bottom};d.rectangle(d.user,&lo,&hi,(v.left_hover||v.left_pressed)?t.colors[3]:t.colors[0],v.radius,0xf0);
    at={(v.left1+v.left0)*0.5f+(n.origin.x+n.position.x),n.origin.y+n.position.y};d.text(d.user,&at,t.colors[1],t.text_size,u"-",0x1000);
    x=n.origin.x+n.position.x;y=n.position.y+n.origin.y;
    lo={x+v.right0,y+v.top};hi={x+v.right1,y+v.bottom};d.rectangle(d.user,&lo,&hi,(v.right_hover||v.right_pressed)?t.colors[3]:t.colors[0],v.radius,0xf0);
    at={(v.right0+v.right1)*0.5f+(n.origin.x+n.position.x),n.position.y+n.origin.y};d.text(d.user,&at,t.colors[1],t.text_size,u"+",0x1000);
    char16_t number[8];decimal(value,number);const auto width=d.measure(d.user,t.text_size,number,0);
    at={((v.suffix_x-v.gap)-width)+(n.origin.x+n.position.x),n.position.y+n.origin.y+0.0f};d.text(d.user,&at,t.colors[2],t.text_size,number,0);
    at={n.origin.x+n.position.x+v.suffix_x,n.position.y+n.origin.y+0.0f};d.text(d.user,&at,t.colors[2],t.text_size,v.suffix,0);
}
}
