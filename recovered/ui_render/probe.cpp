#include "ui_render.hpp"
#include <cstring>
namespace UI=neptune::ui;
extern "C" __declspec(dllexport) std::uint32_t ui_probe(unsigned mode,void* node,std::uint64_t origin,const UI::Theme* theme,const UI::Drawing* source_drawing,const neptune::font::RasterMemory* memory){
    auto copy=*source_drawing;copy.fail_fast=[](void*,std::uint32_t code){throw code;};const auto* drawing=&copy;
    UI::Point point;std::memcpy(&point,&origin,8);
    try{
    switch(mode){
    case 0:UI::panel(*static_cast<UI::Panel*>(node),point,*theme,*drawing);break;
    case 1:UI::checkbox(*static_cast<UI::Checkbox*>(node),point,*theme,*drawing);break;
    case 2:UI::toggle(*static_cast<UI::Toggle*>(node),point,*theme,*drawing);break;
    case 3:UI::release_nodes(*static_cast<UI::Node**>(node),*memory);break;
    case 4:UI::help(*static_cast<UI::Help*>(node),point,*theme,*drawing);break;
    case 5:UI::label(*static_cast<UI::Label*>(node),point,*theme,*drawing);break;
    case 6:UI::slider(*static_cast<UI::Slider*>(node),point,*theme,*drawing);break;
    case 7:UI::stepper(*static_cast<UI::Stepper*>(node),point,*theme,*drawing);break;
    case 8:UI::button(*static_cast<UI::Button*>(node),point,*theme,*drawing);break;
    case 9:UI::input(*static_cast<UI::Input*>(node),point,*theme,*drawing);break;
    case 10:UI::key_bind(*static_cast<UI::KeyBind*>(node),point,*theme,*drawing);break;
    case 11:UI::color_select(*static_cast<UI::ColorSelect*>(node),point,*theme,*drawing);break;
    case 12:UI::radio(*static_cast<UI::Radio*>(node),point,*theme,*drawing);break;
    case 13:UI::tabs(*static_cast<UI::Tabs*>(node),point,*theme,*drawing);break;
    case 14:UI::dropdown(*static_cast<UI::Dropdown*>(node),point,*theme,*drawing);break;
    }
    return 0;
    }catch(std::uint32_t code){return 0x80000000u|code;}
}
extern "C" __declspec(dllexport) std::uint32_t window_probe(unsigned mode,void* node,std::uint64_t origin,const UI::Theme* theme,const UI::Drawing* source,UI::WindowStatus* status,const UI::Synchronization* sync){
    auto drawing=*source;drawing.fail_fast=[](void*,std::uint32_t code){throw code;};UI::Point point;std::memcpy(&point,&origin,8);
    try{if(mode==0)UI::window(*static_cast<UI::Window*>(node),point,*theme,drawing,*status,*sync);else UI::render(static_cast<UI::Node*>(node),point,*theme,drawing,*status,*sync);return 0;}
    catch(std::uint32_t code){return 0x80000000u|code;}
}
