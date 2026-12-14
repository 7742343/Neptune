#pragma once
#include "../ui_render/ui_render.hpp"
namespace neptune::ui::construction {
using Labels=const char16_t*const*;
float button(Button&,Point,float,Node*,Labels,void(*)(),const Theme&,const Drawing&); // 7F2B4
float checkbox(Checkbox&,Point,Node*,Labels,std::uint8_t*,const Theme&,const Drawing&); // 7F51C
float color_select(ColorSelect&,Point,float,Node*,Window*,Labels,std::uint16_t*,const Theme&,const Drawing&); // 7F644
float dropdown(Dropdown&,Point,float,Node*,Window*,Labels,Labels,std::int16_t*,std::int16_t*,std::uint8_t,std::uint8_t,float,const Theme&,const Drawing&); // 7F888
float panel(Panel&,Point,Point,Node*,Labels,const Theme&,const Drawing&); // 7FBEC
void help(Help&,Point,Node*,Window*,Labels,std::uint8_t,const Theme&); // 7FE0C: pixel coordinates
float input(Input&,Point,float,float,Node*,Labels,char16_t*,std::uint64_t,std::uint8_t,std::uint8_t(*)(const char16_t*),const Theme&,const Drawing&); // 7FEE4
float key_bind(KeyBind&,Point,float,Node*,Labels,std::int16_t*,const Theme&,const Drawing&); // 800F4
void label(Label&,Point,Node*,Labels,const std::uint8_t*,const Theme&,const Drawing&); // 80354
void window(Window&,Point,Point,Labels,const Theme&); // 804F4: pixel coordinates
float radio(Radio&,Point,Node*,std::uint8_t,float,Labels,Labels,Labels,std::int16_t*,Labels,const Theme&,const Drawing&); // 806D0
float slider(Slider&,Point,float,Node*,Labels,Labels,std::int16_t*,std::int16_t,std::int16_t,std::int16_t,const Theme&,const Drawing&); // 80B18
float stepper(Stepper&,Point,float,Node*,Labels,Labels,std::int16_t*,std::int16_t,std::int16_t,std::int16_t,const Theme&,const Drawing&); // 80E8C
void page(Panel&,Node*,Labels,const Theme&); // 812C0
void tabs(Tabs&,Point,Point,Node*,const Theme&); // 812F0
float toggle(Toggle&,Point,float,Node*,Labels,std::uint8_t*,const Theme&,const Drawing&); // 813A0
void layout_tabs(Tabs&,const Theme&,const Drawing&); // 7B70C
// The original wrappers use native text at index 0 and one fallback at 1..12.
struct Bilingual {const char16_t* native;const char16_t* fallback;};
float button(Button&,Point,float,Node*,Bilingual,void(*)(),const Theme&,const Drawing&); // 7F4B0
float dynamic_button(Button&,Point,float,Node*,const char16_t**,void(*)(),const Theme&,const Drawing&); // 7F258
float checkbox(Checkbox&,Point,Node*,Bilingual,std::uint8_t*,const Theme&,const Drawing&); // 7F5E0
float color_select(ColorSelect&,Point,float,Node*,Window*,Bilingual,std::uint16_t*,const Theme&,const Drawing&); // 7F814
float dropdown(Dropdown&,Point,float,Node*,Window*,Bilingual,Labels,std::int16_t*,std::int16_t*,std::uint8_t,std::uint8_t,float,const Theme&,const Drawing&); // 7FB4C
float panel(Panel&,Point,Point,Node*,Bilingual,const Theme&,const Drawing&); // 7FDA8
void help(Help&,Point,Node*,Window*,Bilingual,std::uint8_t,const Theme&); // 7FE7C
float key_bind(KeyBind&,Point,float,Node*,Bilingual,std::int16_t*,const Theme&,const Drawing&); // 802A8
void label(Label&,Point,Node*,Bilingual,const std::uint8_t*,const Theme&,const Drawing&); // 80490
void dynamic_label(Label&,Point,Node*,const char16_t**,const std::uint8_t*,const Theme&,const Drawing&); // 80314
float radio(Radio&,Point,Node*,std::uint8_t,float,Bilingual,Bilingual,Bilingual,std::int16_t*,Bilingual,const Theme&,const Drawing&); // 80978
float slider(Slider&,Point,float,Node*,Bilingual,Bilingual,std::int16_t*,std::int16_t,std::int16_t,std::int16_t,const Theme&,const Drawing&); // 80DAC
float stepper(Stepper&,Point,float,Node*,Bilingual,Bilingual,std::int16_t*,std::int16_t,std::int16_t,std::int16_t,const Theme&,const Drawing&); // 811E0
float toggle(Toggle&,Point,float,Node*,Bilingual,std::uint8_t*,const Theme&,const Drawing&); // 81564
}
