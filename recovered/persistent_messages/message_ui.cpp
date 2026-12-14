#include "message_ui.hpp"
#include "message_labels.hpp"
#include "../graphics_math/trig.hpp"
#include "../text_format/text_format.hpp"
#include <cmath>
#include <cstring>
#include <immintrin.h>

namespace neptune::messages {
namespace {
using ui::Point;
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float floor32(float a){return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(a),9));}
void rectangle(const ui::Drawing& d,Point lo,Point hi,std::uint32_t color,float radius=0,std::uint16_t flags=0){d.rectangle(d.user,&lo,&hi,color,radius,flags);}
void text(const ui::Drawing& d,Point p,std::uint32_t color,float size,const char16_t* s,std::uint16_t flags=0){d.text(d.user,&p,color,size,s,flags);}
bool inside(Point p,Point lo,Point hi){return !(p.x<lo.x||p.y<lo.y||hi.x<=p.x||hi.y<=p.y);}
void hit(std::uint8_t* state,std::size_t source,bool hover,ui::interaction::Keys& keys){
    auto& down=state[2+source];
    if(!hover)down=0;
    else {
        const auto pressed=source?ui::interaction::local_key(keys,1):ui::interaction::remote_key(keys,1);
        if(!pressed)down=0;
        else {if(state[source]&&!down)state[4+source]=1;down=1;}
    }
    state[source]=hover?1:0;
}
bool present(Point p){std::uint64_t value;std::memcpy(&value,&p,sizeof(value));return value!=0;}
std::int32_t subtract32(std::int32_t a,std::int32_t b){auto v=static_cast<std::uint32_t>(a)-static_cast<std::uint32_t>(b);std::int32_t result;std::memcpy(&result,&v,4);return result;}
std::int64_t subtract64(std::int64_t a,std::int64_t b){auto v=static_cast<std::uint64_t>(a)-static_cast<std::uint64_t>(b);std::int64_t result;std::memcpy(&result,&v,8);return result;}
void button_draw(const ui::Theme& t,const ui::Drawing& d,Point lo,float width,float height,std::uint32_t color,const char16_t* label){
    rectangle(d,lo,{width+lo.x,height+lo.y},color,t.row_height*0.3f,0xf0);
    text(d,{width*0.5f+lo.x,(height*0.5f-t.line_height*0.5f)+lo.y},t.colors[1],t.text_size,label,0x1000);
}
}
std::uint64_t measure_lines(const char16_t* string,float size,float& width,const ui::Drawing& d){
    auto* begin=string;auto* at=string;std::uint64_t count=0;float best=0;
    for(;*at;++at)if(*at==u'\n'){
        best=maximum(d.measure(d.user,size,begin,static_cast<std::uint64_t>(at-begin)),best);
        ++count;begin=at; // original retains the newline at the next span's start
    }
    width=maximum(d.measure(d.user,size,begin,static_cast<std::uint64_t>(at-begin)),best);
    return count;
}
void render(View s,const Api& api,const ui::frame::Settings& settings,const ui::frame::System& system,
            ui::interaction::Keys& keys,const ui::Theme& t,const ui::Drawing& d,
            std::int32_t language,std::uint8_t escape_blocked){
    Action accept=nullptr,cancel=nullptr;api.enter(api.user);auto* n=s.head;
    if(!n){s.active=0;api.leave(api.user);return;}
    float width;const auto line_breaks=measure_lines(n->text,t.text_size,width,d);
    const auto line_count=line_breaks+1;
    const float center_x=static_cast<float>(subtract32(t.viewport[2],t.viewport[0]))*0.5f;
    const float center_y=static_cast<float>(subtract32(t.viewport[3],t.viewport[1]))*0.5f;
    width=maximum(t.row_height*2.0f+width,t.row_height*20.0f);
    const float left=center_x-width*0.5f,right=width*0.5f+center_x;
    const float rows=maximum(7.28f,static_cast<float>(line_count)+3.28f);
    const float half_height=rows*t.row_height*0.5f;
    const float top=center_y-half_height,bottom=center_y+half_height;
    rectangle(d,{left,top},{right,bottom},t.colors[0]);
    const float inner_left=left+2.0f;
    rectangle(d,{inner_left,t.row_height+1.0f+top},{right-2.0f,bottom-2.0f},t.colors[1]);
    text(d,{inner_left,(t.row_height-t.line_height)*0.501f+1.0f+top},t.colors[1],t.text_size,(n->kind?labels::fatal:labels::notice)[language]);
    Point line{center_x-0.0f,center_y-(static_cast<float>(line_breaks)*t.row_height*0.5f+t.row_height*0.25f)};
    auto* begin=n->text;
    for(std::uint64_t i=0;i<line_count;++i){
        auto* end=begin;while(*end&&*end!=u'\n')++end;
        const auto bytes=*end==u'\n'?static_cast<std::int32_t>(end-begin)*2+2:0;
        d.text_n(d.user,&line,n->kind?t.colors[0]:t.colors[2],t.text_size,begin,bytes,0x1000);
        begin=end+1;line.y=line.y+t.row_height;
    }
    const Point remote{
        static_cast<float>(settings.target_mouse.x)*settings.scale.x-(static_cast<float>(t.viewport[0])-static_cast<float>(settings.target_origin.x)),
        static_cast<float>(settings.target_mouse.y)*settings.scale.y-(static_cast<float>(t.viewport[1])-static_cast<float>(settings.target_origin.y))};
    ui::frame::PointI native_cursor;system.cursor(system.user,&native_cursor);
    const Point local{static_cast<float>(subtract32(native_cursor.x,t.viewport[0])),static_cast<float>(subtract32(native_cursor.y,t.viewport[1]))};
    const float radius=((t.row_height+1.0f)-2.6f)*0.5f;
    const Point close{floor32((right-2.5f)-radius),floor32(top+1.5f+radius)};
    const float rx=close.x-remote.x,ry=close.y-remote.y;
    hit(n->interaction,0,!(radius<std::sqrt(rx*rx+ry*ry)),keys);
    const float lx=close.x-local.x,ly=close.y-local.y;
    hit(n->interaction,1,!(radius<std::sqrt(ly*ly+lx*lx)),keys);
    const bool hover=n->interaction[0]||n->interaction[1];
    d.circle(d.user,&close,radius,t.colors[1],0);
    const float dx=graphics_math::cosine(0.7853981852531433f)*(radius-3.0f);
    const float dy=graphics_math::sine(0.7853981852531433f)*(radius-3.0f);
    const float xh=dx+close.x,xl=close.x-dx;
    const float yh=(dy+close.y)-0.5f,yl=(close.y-dy)-0.5f;
    const std::uint32_t cross_color=hover?t.colors[3]:t.colors[0];
    const Point q1[4]={{xh-0.5f,yl},{(xh-0.5f)+1.0f,yl+1.0f},{(xl-0.5f)+1.0f,yh+1.0f},{xl-0.5f,yh}};
    const Point q2[4]={{xl+0.5f,yl},{xh+0.5f,yh},{(xh+0.5f)-1.0f,yh+1.0f},{(xl+0.5f)-1.0f,yl+1.0f}};
    d.quad(d.user,q1,cross_color);d.quad(d.user,q2,cross_color);
    std::int32_t remaining=0;
    if(n->seconds>0){remaining=subtract32(n->seconds,static_cast<std::int32_t>(subtract64(api.clock(api.user),n->started)/10000000));if(remaining<0)remaining=0;}
    const bool confirmation=n->seconds>0&&n->confirmation;
    if(!confirmation){
        const auto* label=(n->kind?labels::exit:labels::accept)[language];
        const float padding=t.line_height*0.8f;
        const float button_width=d.measure(d.user,t.text_size,label,0)+padding;
        const float r=right-5.0f,b=bottom-5.0f,h=t.row_height*1.1f;
        const Point lo{r-button_width,b-h};
        hit(n->interaction+6,0,inside(remote,lo,{r,b}),keys);hit(n->interaction+6,1,inside(local,lo,{r,b}),keys);
        button_draw(t,d,lo,button_width,h,n->interaction[6]||n->interaction[7]?t.colors[3]:t.colors[0],label);
    }else{
        const auto* wait=(n->choice==1?labels::retry_wait:labels::wait)[language];
        const auto* yes=(n->choice==1?labels::retry:labels::accept)[language];
        const auto* no=(n->choice==1?labels::exit:labels::cancel)[language];
        char16_t caption[116];std::uint64_t argument=static_cast<std::uint32_t>(n->seconds);
        neptune::text::format(caption,wait,&argument);
        const float padding=t.line_height*0.8f;
        const float yes_width=d.measure(d.user,t.text_size,caption,0)+padding;
        const float h=t.row_height*1.1f,r=right-5.0f,b=bottom-5.0f;
        const Point yes_lo{r-yes_width,b-h};
        if(remaining<1){hit(n->interaction+6,0,inside(remote,yes_lo,{r,b}),keys);hit(n->interaction+6,1,inside(local,yes_lo,{r,b}),keys);}
        else {n->interaction[6]=0;n->interaction[7]=0;n->interaction[8]=0;n->interaction[9]=0;}
        if(remaining>0){argument=static_cast<std::uint32_t>(remaining);neptune::text::format(caption,wait,&argument);yes=caption;}
        const auto color=remaining>0?t.colors[5]:(n->interaction[6]||n->interaction[7]?t.colors[3]:t.colors[0]);
        button_draw(t,d,yes_lo,yes_width,h,color,yes);
        const float no_padding=t.line_height*0.8f;
        const float no_width=d.measure(d.user,t.text_size,no,0)+no_padding;
        const float no_right=yes_lo.x-5.0f,no_height=t.row_height*1.1f;
        const Point no_lo{no_right-no_width,b-no_height};
        hit(n->interaction+12,0,inside(remote,no_lo,{no_right,b}),keys);hit(n->interaction+12,1,inside(local,no_lo,{no_right,b}),keys);
        button_draw(t,d,no_lo,no_width,no_height,n->interaction[12]||n->interaction[13]?t.colors[3]:t.colors[0],no);
    }
    if(present(remote))ui::overlays::cursor(remote,settings.animated_cursor!=0,t,d);
    if(present(local))ui::overlays::cursor(local,settings.animated_cursor!=0,t,d);
    bool remove=false;
    if(confirmation){
        if(n->interaction[4]||n->interaction[5]||n->interaction[16]||n->interaction[17]||(!escape_blocked&&ui::interaction::combined_key(keys,27))){cancel=n->cancel;remove=true;}
        else if((n->interaction[10]||n->interaction[11])&&remaining<1){accept=n->accept;remove=true;}
    }else if(n->interaction[4]||n->interaction[5]||n->interaction[10]||n->interaction[11]||(!escape_blocked&&ui::interaction::combined_key(keys,27))){
        if(n->kind)s.exit_requested=1;else remove=true;
    }
    if(remove){s.head=n->next;api.release(api.user,n->text);api.release(api.user,n);}
    api.leave(api.user);if(accept)accept();if(cancel)cancel();
}
void render(State& s,const Api& api,const ui::frame::Settings& settings,const ui::frame::System& system,
            ui::interaction::Keys& keys,const ui::Theme& t,const ui::Drawing& d,
            std::int32_t language,std::uint8_t escape_blocked){
    render(view(s),api,settings,system,keys,t,d,language,escape_blocked);
}
}
