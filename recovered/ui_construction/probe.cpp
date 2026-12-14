#include "ui_construction.hpp"
namespace UI=neptune::ui;namespace N=UI::construction;
struct Parameters {
    UI::Point position,size;float width,field_width;UI::Node* next;UI::Window* owner;
    N::Labels labels,secondary,tertiary,options;void* value;std::int16_t* count;void* callback;
    std::uint64_t capacity;std::uint8_t flag,flag2;std::int16_t minimum,maximum,step;
};
static_assert(sizeof(Parameters)==112&&offsetof(Parameters,flag)==104);
static N::Bilingual pair(N::Labels p){return {p[0],p[1]};}
static float construction_probe_impl(unsigned mode,void* node,const Parameters* p,const UI::Theme* t,const UI::Drawing* d){
    switch(mode){
    case 0:return N::button(*static_cast<UI::Button*>(node),p->position,p->width,p->next,p->labels,reinterpret_cast<void(*)()>(p->callback),*t,*d);
    case 1:return N::checkbox(*static_cast<UI::Checkbox*>(node),p->position,p->next,p->labels,static_cast<std::uint8_t*>(p->value),*t,*d);
    case 2:return N::color_select(*static_cast<UI::ColorSelect*>(node),p->position,p->width,p->next,p->owner,p->labels,static_cast<std::uint16_t*>(p->value),*t,*d);
    case 3:return N::dropdown(*static_cast<UI::Dropdown*>(node),p->position,p->width,p->next,p->owner,p->labels,p->options,p->count,static_cast<std::int16_t*>(p->value),p->flag,p->flag2,p->field_width,*t,*d);
    case 4:return N::panel(*static_cast<UI::Panel*>(node),p->position,p->size,p->next,p->labels,*t,*d);
    case 5:N::help(*static_cast<UI::Help*>(node),p->position,p->next,p->owner,p->labels,p->flag,*t);break;
    case 6:return N::input(*static_cast<UI::Input*>(node),p->position,p->width,p->field_width,p->next,p->labels,static_cast<char16_t*>(p->value),p->capacity,p->flag,reinterpret_cast<std::uint8_t(*)(const char16_t*)>(p->callback),*t,*d);
    case 7:return N::key_bind(*static_cast<UI::KeyBind*>(node),p->position,p->width,p->next,p->labels,static_cast<std::int16_t*>(p->value),*t,*d);
    case 8:N::label(*static_cast<UI::Label*>(node),p->position,p->next,p->labels,static_cast<std::uint8_t*>(p->value),*t,*d);break;
    case 9:N::window(*static_cast<UI::Window*>(node),p->position,p->size,p->labels,*t);break;
    case 10:return N::radio(*static_cast<UI::Radio*>(node),p->position,p->next,p->flag,p->width,p->labels,p->secondary,p->tertiary,static_cast<std::int16_t*>(p->value),p->options,*t,*d);
    case 11:return N::slider(*static_cast<UI::Slider*>(node),p->position,p->width,p->next,p->labels,p->secondary,static_cast<std::int16_t*>(p->value),p->minimum,p->maximum,p->step,*t,*d);
    case 12:return N::stepper(*static_cast<UI::Stepper*>(node),p->position,p->width,p->next,p->labels,p->secondary,static_cast<std::int16_t*>(p->value),p->minimum,p->maximum,p->step,*t,*d);
    case 13:N::page(*static_cast<UI::Panel*>(node),p->next,p->labels,*t);break;
    case 14:N::tabs(*static_cast<UI::Tabs*>(node),p->position,p->size,p->next,*t);break;
    case 15:return N::toggle(*static_cast<UI::Toggle*>(node),p->position,p->width,p->next,p->labels,static_cast<std::uint8_t*>(p->value),*t,*d);
    case 16:N::layout_tabs(*static_cast<UI::Tabs*>(node),*t,*d);break;
    case 17:return N::dynamic_button(*static_cast<UI::Button*>(node),p->position,p->width,p->next,const_cast<const char16_t**>(p->secondary),reinterpret_cast<void(*)()>(p->callback),*t,*d);
    case 18:return N::button(*static_cast<UI::Button*>(node),p->position,p->width,p->next,pair(p->labels),reinterpret_cast<void(*)()>(p->callback),*t,*d);
    case 19:return N::checkbox(*static_cast<UI::Checkbox*>(node),p->position,p->next,pair(p->labels),static_cast<std::uint8_t*>(p->value),*t,*d);
    case 20:return N::color_select(*static_cast<UI::ColorSelect*>(node),p->position,p->width,p->next,p->owner,pair(p->labels),static_cast<std::uint16_t*>(p->value),*t,*d);
    case 21:return N::dropdown(*static_cast<UI::Dropdown*>(node),p->position,p->width,p->next,p->owner,pair(p->labels),p->options,p->count,static_cast<std::int16_t*>(p->value),p->flag,p->flag2,p->field_width,*t,*d);
    case 22:return N::panel(*static_cast<UI::Panel*>(node),p->position,p->size,p->next,pair(p->labels),*t,*d);
    case 23:N::help(*static_cast<UI::Help*>(node),p->position,p->next,p->owner,pair(p->labels),p->flag,*t);break;
    case 24:return N::key_bind(*static_cast<UI::KeyBind*>(node),p->position,p->width,p->next,pair(p->labels),static_cast<std::int16_t*>(p->value),*t,*d);
    case 25:N::dynamic_label(*static_cast<UI::Label*>(node),p->position,p->next,const_cast<const char16_t**>(p->secondary),static_cast<std::uint8_t*>(p->value),*t,*d);break;
    case 26:N::label(*static_cast<UI::Label*>(node),p->position,p->next,pair(p->labels),static_cast<std::uint8_t*>(p->value),*t,*d);break;
    case 27:return N::radio(*static_cast<UI::Radio*>(node),p->position,p->next,p->flag,p->width,pair(p->labels),pair(p->secondary),pair(p->tertiary),static_cast<std::int16_t*>(p->value),pair(p->options),*t,*d);
    case 28:return N::slider(*static_cast<UI::Slider*>(node),p->position,p->width,p->next,pair(p->labels),pair(p->secondary),static_cast<std::int16_t*>(p->value),p->minimum,p->maximum,p->step,*t,*d);
    case 29:return N::stepper(*static_cast<UI::Stepper*>(node),p->position,p->width,p->next,pair(p->labels),pair(p->secondary),static_cast<std::int16_t*>(p->value),p->minimum,p->maximum,p->step,*t,*d);
    case 30:return N::toggle(*static_cast<UI::Toggle*>(node),p->position,p->width,p->next,pair(p->labels),static_cast<std::uint8_t*>(p->value),*t,*d);
    }
    return 0;
}

namespace { struct Failure {};thread_local void(*failure_callback)(void*,std::uint32_t)=nullptr;
void fail(void* user,std::uint32_t code){failure_callback(user,code);throw Failure{};}}
extern "C" __declspec(dllexport) float construction_probe(unsigned mode,void* node,const Parameters* p,const UI::Theme* t,const UI::Drawing* d){
    auto drawing=*d;failure_callback=drawing.fail_fast;drawing.fail_fast=fail;
    try{return construction_probe_impl(mode,node,p,t,&drawing);}catch(const Failure&){return 0;}
}
