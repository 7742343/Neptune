#include "ui_construction.hpp"
namespace neptune::ui::construction {
namespace {
struct Languages {
    const char16_t* text[13];
    explicit Languages(Bilingual b):text{b.native}{for(unsigned i=1;i<13;++i)text[i]=b.fallback;}
};
}
float button(Button& v,Point pos,float width,Node* next,Bilingual text,void(*action)(),const Theme& t,const Drawing& d){
    const Languages l(text);return button(v,pos,width,next,l.text,action,t,d);
}
float dynamic_button(Button& v,Point pos,float width,Node* next,const char16_t** text,void(*action)(),const Theme& t,const Drawing& d){
    button(v,pos,width,next,Bilingual{u"",u""},action,t,d);v.dynamic=text;v.indexed=1;
    return (v.node.size.x-t.line_height*0.2f)-v.right_padding;
}
float checkbox(Checkbox& v,Point pos,Node* next,Bilingual text,std::uint8_t* value,const Theme& t,const Drawing& d){
    const Languages l(text);return checkbox(v,pos,next,l.text,value,t,d);
}
float color_select(ColorSelect& v,Point pos,float width,Node* next,Window* owner,Bilingual text,std::uint16_t* value,const Theme& t,const Drawing& d){
    const Languages l(text);return color_select(v,pos,width,next,owner,l.text,value,t,d);
}
float dropdown(Dropdown& v,Point pos,float width,Node* next,Window* owner,Bilingual text,Labels options,std::int16_t* count,std::int16_t* value,std::uint8_t highlight,std::uint8_t inline_layout,float field_width,const Theme& t,const Drawing& d){
    const Languages l(text);return dropdown(v,pos,width,next,owner,l.text,options,count,value,highlight,inline_layout,field_width,t,d);
}
float panel(Panel& v,Point pos,Point size,Node* next,Bilingual text,const Theme& t,const Drawing& d){
    const Languages l(text);return panel(v,pos,size,next,l.text,t,d);
}
void help(Help& v,Point pos,Node* next,Window* owner,Bilingual text,std::uint8_t alternate,const Theme& t){
    const Languages l(text);help(v,pos,next,owner,l.text,alternate,t);
}
float key_bind(KeyBind& v,Point pos,float width,Node* next,Bilingual text,std::int16_t* value,const Theme& t,const Drawing& d){
    const Languages l(text);return key_bind(v,pos,width,next,l.text,value,t,d);
}
void label(Label& v,Point pos,Node* next,Bilingual text,const std::uint8_t* highlight,const Theme& t,const Drawing& d){
    const Languages l(text);label(v,pos,next,l.text,highlight,t,d);
}
void dynamic_label(Label& v,Point pos,Node* next,const char16_t** text,const std::uint8_t* highlight,const Theme& t,const Drawing& d){
    label(v,pos,next,Bilingual{u"",u""},highlight,t,d);v.dynamic=text;v.indexed=1;
}
float radio(Radio& v,Point pos,Node* next,std::uint8_t horizontal,float width,Bilingual text,Bilingual first,Bilingual second,std::int16_t* value,Bilingual third,const Theme& t,const Drawing& d){
    const Languages l(text),a(first),b(second),c(third);
    return radio(v,pos,next,horizontal,width,l.text,a.text,b.text,value,c.text,t,d);
}
float slider(Slider& v,Point pos,float width,Node* next,Bilingual text,Bilingual suffix,std::int16_t* value,std::int16_t lo,std::int16_t hi,std::int16_t step,const Theme& t,const Drawing& d){
    const Languages l(text),s(suffix);return slider(v,pos,width,next,l.text,s.text,value,lo,hi,step,t,d);
}
float stepper(Stepper& v,Point pos,float width,Node* next,Bilingual text,Bilingual suffix,std::int16_t* value,std::int16_t lo,std::int16_t hi,std::int16_t step,const Theme& t,const Drawing& d){
    const Languages l(text),s(suffix);return stepper(v,pos,width,next,l.text,s.text,value,lo,hi,step,t,d);
}
float toggle(Toggle& v,Point pos,float width,Node* next,Bilingual text,std::uint8_t* value,const Theme& t,const Drawing& d){
    const Languages l(text);return toggle(v,pos,width,next,l.text,value,t,d);
}
}
