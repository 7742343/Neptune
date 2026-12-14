#include "ui_construction.hpp"
#include <cstring>
#include <smmintrin.h>
namespace neptune::ui::construction {
namespace {
float down(float n){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(n),9));}
float up(float n){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(n),10));}
float nearest(float n){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(n),8));}
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
const char16_t* selected(Labels labels,const Theme& t){return labels[t.preset_index];}
float measure(const Drawing& d,float size,const char16_t* text){return d.measure(d.user,size,text,0);}
float help_width(Node* next,const Theme& t,const Drawing& d){return next&&next->kind==1?measure(d,t.text_size,u"(?)"):0.0f;}
void base(Node& n,Point pos,Node* next,const Theme& t){n.children=nullptr;n.next=next;n.visible=1;n.position={down(pos.x*t.row_height),down(pos.y*t.row_height)};}
void fit(float width,float available,float& size,float& height,const Drawing& d){if(available<width){size=maximum(6.0f,down(((available*size)/width)*4.0f)*0.25f);height=up(d.font_height(d.user,size));}}
void decimal(std::int16_t v,char16_t* out){std::int32_t n=v;if(n<0){*out++=u'-';n=-n;}char16_t r[6];unsigned k=0;do{r[k++]=static_cast<char16_t>(u'0'+n%10);n/=10;}while(n);while(k)*out++=r[--k];*out=0;}
std::int64_t earlier(std::int64_t now){auto bits=std::uint64_t(now)-2000000;std::int64_t value;std::memcpy(&value,&bits,8);return value;}
}
float button(Button& v,Point pos,float width,Node* next,Labels labels,void(*action)(),const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.activate=action;v.remote_down=v.local_down=v.hovered=v.pressed=0;
    v.label=selected(labels,t);v.dynamic=nullptr;v.indexed=0;v.node.size={width*t.row_height,t.line_height*2.0f};
    v.right_padding=help_width(next,t,d);v.font_size=t.text_size;v.text_height=t.line_height;
    if(!v.label)return 0.0f;
    std::int32_t lines=0;const auto text_width=measure_button_lines(v.label,v.font_size,&lines,d);
    const float available=(v.node.size.x-t.line_height*0.4f)-v.right_padding;
    if(available<text_width)v.font_size=maximum(6.0f,down(((v.font_size*available)/text_width)*4.0f)*0.25f);
    if(lines>1)v.font_size=minimum(v.font_size,maximum(6.0f,t.text_size-2.0f));
    v.text_height=up(d.font_height(d.user,v.font_size));
    const auto measured=measure_button_lines(v.label,v.font_size,nullptr,d);
    return nearest((v.node.size.x-v.right_padding)*0.5f)+measured*0.5f;
}
float checkbox(Checkbox& v,Point pos,Node* next,Labels labels,std::uint8_t* value,const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.value=value;v.remote_down=v.local_down=v.local_hover=v.remote_hover=0;v.label=selected(labels,t);
    v.node.size={measure(d,t.text_size,v.label)+t.line_height*1.2f,t.line_height};return v.node.size.x;
}
float color_select(ColorSelect& v,Point pos,float width,Node* next,Window* owner,Labels labels,std::uint16_t* value,const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.hovered=v.pressed=v.remote_down=v.local_down=v.opening=v.pending=0;v.overflow_x=v.overflow_y=0;v.value=value;v.hovered_color=v.pressed_color=static_cast<std::uint32_t>(-3);v.owner=owner;
    v.label=selected(labels,t);v.node.size={width*t.row_height,t.row_height};v.font_size=t.text_size;v.text_height=t.line_height;
    const auto text_width=measure(d,v.font_size,v.label);const float available=(v.node.size.x-t.line_height*2.2f)-help_width(next,t,d);
    fit(text_width,available,v.font_size,v.text_height,d);return measure(d,v.font_size,v.label);
}
float dropdown(Dropdown& v,Point pos,float width,Node* next,Window* owner,Labels labels,Labels options,std::int16_t* count,std::int16_t* value,std::uint8_t highlight,std::uint8_t inline_layout,float field_width,const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.owner=owner;v.options=options;v.count=count;v.value=value;
    v.opening=v.pending=v.remote_down=v.local_down=v.hovered=v.pressed=0;v.pressed_index=v.hovered_index=-2;
    v.label=selected(labels,t);v.highlight=highlight;v.inline_layout=inline_layout;v.node.size={width*t.row_height,t.row_height*2.0f};
    if(!inline_layout){v.width=v.node.size.x;v.begin.x=v.node.position.x+0.0f;v.end.x=v.begin.x+v.node.size.x;v.caption_offset=t.line_height+1.0f;}
    else{v.width=field_width*t.row_height;v.begin.x=(v.node.size.x-v.width)+v.node.position.x;v.end.x=v.begin.x+v.width;v.caption_offset=(t.row_height-t.line_height)*-0.5f;}
    v.begin.y=v.caption_offset+v.node.position.y;v.end.y=v.begin.y+t.row_height;
    v.font_size=t.text_size;v.text_height=t.line_height;const auto text_width=measure(d,v.font_size,v.label);const auto extra=help_width(next,t,d);
    float available=v.node.size.x;if(inline_layout)available=(available-v.width)-t.line_height*0.2f;
    fit(text_width,available-extra,v.font_size,v.text_height,d);return measure(d,v.font_size,v.label);
}
float panel(Panel& v,Point pos,Point size,Node* next,Labels labels,const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.node.size={size.x*t.row_height,size.y*t.row_height};v.label=selected(labels,t);if(!v.label)v.label=u"";
    v.title_width=help_width(next,t,d);v.font_size=t.text_size;v.title_height=t.line_height;
    const auto width=measure(d,v.font_size,v.label);fit(width,(v.node.size.x-t.line_height*0.4f)-v.title_width,v.font_size,v.title_height,d);
    const auto measured=measure(d,v.font_size,v.label);return nearest((v.node.size.x-v.title_width)*0.5f)+measured*0.5f;
}
void help(Help& v,Point pos,Node* next,Window* owner,Labels labels,std::uint8_t alternate,const Theme& t){
    v.node.position={down(pos.x),down(pos.y)};v.node.size={t.row_height,t.row_height};v.node.children=nullptr;v.node.next=next;v.node.visible=1;v.label=selected(labels,t);v.owner=owner;v.alternate=alternate;v.hovered=v.pressed=0;
}
float input(Input& v,Point pos,float width,float field_width,Node* next,Labels labels,char16_t* value,std::uint64_t capacity,std::uint8_t masked,std::uint8_t(*validate)(const char16_t*),const Theme& t,const Drawing& d){
    if(masked&&capacity!=32){d.fail_fast(d.user,7);return 0;}
    base(v.node,pos,next,t);v.remote_down=v.local_down=v.hovered=v.pressed=v.focused=v.editing=0;v.last_character=0;v.blink_offset=v.last_character_at=v.last_paste_at=0;
    v.label=selected(labels,t);v.value=value;v.capacity=capacity;v.masked=masked;v.validate=validate;v.node.size={width*t.row_height,t.row_height};v.width=field_width*t.row_height;
    v.font_size=t.text_size;v.text_height=t.line_height;const auto measured=measure(d,v.font_size,v.label);const auto extra=help_width(next,t,d);
    fit(measured,((v.node.size.x-v.width)-t.line_height*0.2f)-extra,v.font_size,v.text_height,d);return measure(d,v.font_size,v.label);
}
float key_bind(KeyBind& v,Point pos,float width,Node* next,Labels labels,std::int16_t* value,const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.value=value;v.hovered=v.pressed=v.remote_down=v.local_down=v.capturing=v.pending=0;v.label=selected(labels,t);v.node.size={width*t.row_height,t.row_height};
    v.font_size=t.text_size;v.text_height=t.line_height;const auto measured=measure(d,v.font_size,v.label);const auto available=(v.node.size.x-t.line_height*4.8f)-help_width(next,t,d);
    fit(measured,available,v.font_size,v.text_height,d);return measure(d,v.font_size,v.label);
}
void label(Label& v,Point pos,Node* next,Labels labels,const std::uint8_t* highlight,const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.highlight=highlight;v.label=selected(labels,t);v.dynamic=nullptr;v.indexed=0;v.font_size=t.text_size;v.text_height=t.line_height;
    if(v.label){const auto width=measure(d,v.font_size,v.label);fit(width,t.row_height*10.0f,v.font_size,v.text_height,d);}
}
void window(Window& v,Point pos,Point size,Labels labels,const Theme& t){
    v.node.position={down(pos.x),down(pos.y)};v.node.size=size;v.node.children=nullptr;v.node.next=nullptr;v.node.visible=1;v.label=selected(labels,t);v.remote_cursor=v.local_cursor={0,0};
    const auto y=v.node.position.y+1.5f;const auto right=(v.node.position.x+v.node.size.x)-2.5f;
    v.close_radius=((t.row_height+1.0f)-3.0f)*0.5f;const auto close_x=right-v.close_radius;
    v.close_position={down(close_x),down(y+v.close_radius)};v.close_hover=v.close_pressed=v.remote_close_down=v.local_close_down=0;
    v.minimize_radius=((t.row_height+1.0f)-3.0f)*0.5f;
    v.minimize_position={down(((close_x-2.5f)-v.close_radius)-v.minimize_radius),down(y+v.minimize_radius)};
    v.minimize_hover=v.minimize_pressed=v.remote_minimize_down=v.local_minimize_down=0;v.remote_drag_hover=v.local_drag_hover=v.remote_drag_down=v.local_drag_down=v.remote_dragging=v.local_dragging=0;
}
float radio(Radio& v,Point pos,Node* next,std::uint8_t horizontal,float width,Labels labels,Labels first,Labels second,std::int16_t* value,Labels third,const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.remote_hover=v.local_hover=v.remote_down=v.local_down=0;v.value=value;v.horizontal=horizontal;
    v.label=selected(labels,t);v.first=selected(first,t);v.second=selected(second,t);v.third=third?selected(third,t):nullptr;
    v.reserved_60=measure(d,t.text_size,v.label);v.first_width=measure(d,t.text_size,v.first);v.second_width=measure(d,t.text_size,v.second);v.third_width=v.third?measure(d,t.text_size,v.third):0.0f;
    const auto extra=help_width(next,t,d);float available;
    if(!horizontal){auto first_width=t.line_height*1.2f+v.first_width;auto second_width=t.line_height*1.2f+v.second_width;if(first_width<=v.reserved_60+extra)first_width=v.reserved_60+extra;if(second_width<=first_width)second_width=first_width;v.node.size.x=second_width;available=v.reserved_60+1.0f;}
    else{v.node.size.x=width*t.row_height;available=v.node.size.x;}
    v.node.size.y=float((horizontal^1)+2)*t.row_height;v.font_size=t.text_size;v.text_height=t.line_height;
    fit(v.reserved_60,available-extra,v.font_size,v.text_height,d);return v.reserved_60;
}
float slider(Slider& v,Point pos,float width,Node* next,Labels labels,Labels suffix,std::int16_t* value,std::int16_t lo,std::int16_t hi,std::int16_t step,const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.value=value;v.node.size={width*t.row_height,t.row_height*2.0f};v.displayed=v.from=float(*value);v.changed_at=t.now;v.minimum=lo;v.maximum=hi;v.step=step;v.label=selected(labels,t);v.suffix=selected(suffix,t);v.remote_down=v.local_down=v.hovered=v.pressed=0;
    v.font_size=t.text_size;v.text_height=t.line_height;const auto measured=measure(d,v.font_size,v.label);char16_t number[32];decimal(hi,number);const auto extra=help_width(next,t,d);
    const auto nwidth=measure(d,t.text_size,number);const auto swidth=measure(d,t.text_size,v.suffix);
    fit(measured,(((v.node.size.x-nwidth)-t.line_height*0.25f)-swidth)-extra,v.font_size,v.text_height,d);return measure(d,v.font_size,v.label);
}
float stepper(Stepper& v,Point pos,float width,Node* next,Labels labels,Labels suffix,std::int16_t* value,std::int16_t lo,std::int16_t hi,std::int16_t step,const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.value=value;v.minimum=lo;v.maximum=hi;v.step=step;v.node.size={width*t.row_height,t.row_height};v.label=selected(labels,t);v.suffix=selected(suffix,t);
    v.left_hover=v.right_hover=v.left_pressed=v.right_pressed=v.local_left_down=v.local_right_down=v.remote_left_down=v.remote_right_down=0;
    const auto button_width=t.line_height*1.6f,padding=t.line_height*0.4f;const auto suffix_width=measure(d,t.text_size,v.suffix);
    v.right1=v.node.size.x;v.right0=v.left1=v.node.size.x-button_width;v.left0=v.left1-button_width;v.suffix_x=(v.left0-padding)-suffix_width;
    const auto half=(t.row_height-t.line_height)*0.5f;v.top=-half;v.bottom=(half+t.line_height)-1.0f;v.hit_bottom=half+t.line_height;v.gap=t.line_height*0.25f;v.radius=t.line_height*0.5f;
    v.font_size=t.text_size;v.text_height=t.line_height;const auto measured=measure(d,v.font_size,v.label);char16_t number[32];decimal(hi,number);const auto number_width=measure(d,t.text_size,number);const auto extra=help_width(next,t,d);
    const auto available=(v.node.size.x-(((((number_width+v.gap)+suffix_width)+padding)+button_width)+button_width))-extra;
    fit(measured,available,v.font_size,v.text_height,d);return measure(d,v.font_size,v.label);
}
void page(Panel& v,Node* next,Labels labels,const Theme& t){v.node.next=next;v.node.position={0,0};v.node.children=nullptr;v.node.visible=1;v.label=selected(labels,t);}
void tabs(Tabs& v,Point pos,Point size,Node* next,const Theme& t){base(v.node,pos,next,t);v.node.size={size.x*t.row_height,size.y*t.row_height};v.remote_down=v.local_down=v.local_hover=v.remote_hover=0;v.hovered=v.pressed=-1;v.selected=0;v.header_bottom=down(t.line_height*1.4f)+1.0f;}
float toggle(Toggle& v,Point pos,float width,Node* next,Labels labels,std::uint8_t* value,const Theme& t,const Drawing& d){
    base(v.node,pos,next,t);v.value=value;v.observed=*value;v.hovered=v.pressed=v.remote_down=v.local_down=0;v.changed_at=earlier(t.now);v.label=selected(labels,t);v.node.size={width*t.row_height,t.row_height};v.font_size=t.text_size;v.text_height=t.line_height;
    const auto measured=measure(d,v.font_size,v.label);const auto available=(v.node.size.x-t.line_height*2.2f)-help_width(next,t,d);fit(measured,available,v.font_size,v.text_height,d);return measure(d,v.font_size,v.label);
}
void layout_tabs(Tabs& v,const Theme& t,const Drawing& d){
    auto* page=v.node.children;v.count=0;
    do{if(static_cast<std::uint32_t>(v.count)>9){d.fail_fast(d.user,7);return;}v.pages[v.count++]=reinterpret_cast<Panel*>(page);page->visible=0;page=page->next;}while(page);
    v.pages[v.selected]->node.visible=1;
    for(std::int32_t i=0;i<v.count;++i)measure(d,t.text_size,v.pages[i]->label);
    float x=2.0f;
    for(std::int32_t i=0;i<v.count;++i){v.begin[i]={x,2.0f};x=nearest((v.node.size.x-(float(v.count-1)+float(v.count-1)))/float(v.count))+2.0f+x;v.end[i]={x-2.0f,v.header_bottom};}
    v.end[v.count-1].x=v.node.size.x-2.0f;
    for(std::int32_t i=0;i<v.count;++i)v.caption[i]={(v.begin[i].x+v.end[i].x)*0.5f,t.line_height*0.2f+1.0f};
}
}
