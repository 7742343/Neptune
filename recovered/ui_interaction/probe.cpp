#include "ui_interaction.hpp"
#include <cstring>
namespace I=neptune::ui::interaction;
namespace UI=neptune::ui;
#define EXPORT extern "C" __declspec(dllexport)
EXPORT std::int32_t interaction_probe(unsigned mode,void* object,std::uint64_t bits,unsigned source,I::Keys* keys,I::Runtime* runtime,const UI::Theme* theme,const I::Platform* platform){
    UI::Point point;std::memcpy(&point,&bits,8);const bool remote=source!=0;
    switch(mode){
        case 0:return I::remote_key(*keys,static_cast<std::int32_t>(bits));
        case 1:return I::local_key(*keys,static_cast<std::int32_t>(bits));
        case 2:return I::combined_key(*keys,static_cast<std::int32_t>(bits));
        case 3:return I::pressed_key(*keys,remote);
        case 4:return I::typed_character(*keys,source);
        case 5:return I::radio_hit(*static_cast<UI::Radio*>(object),point,*theme);
        case 6:return I::tabs_hit(*static_cast<UI::Tabs*>(object),point);
        case 7:return I::dropdown_hit(*static_cast<UI::Dropdown*>(object),point,remote,*theme);
        case 8:return I::color_hit(*static_cast<UI::ColorSelect*>(object),point,*theme);
        case 9:return I::key_hit(*static_cast<UI::KeyBind*>(object),point,*theme);
        case 10:return I::window_drag_hit(*static_cast<UI::Window*>(object),point,*theme);
        case 11:I::reset(static_cast<UI::Node*>(object),runtime->capture);break;
        case 12:I::checkbox(*static_cast<UI::Checkbox*>(object),point,remote,*keys);break;
        case 13:I::toggle(*static_cast<UI::Toggle*>(object),point,remote,*keys);break;
        case 14:I::button(*static_cast<UI::Button*>(object),point,remote,*keys);break;
        case 15:I::radio(*static_cast<UI::Radio*>(object),point,remote,*keys,*theme);break;
        case 16:I::slider(*static_cast<UI::Slider*>(object),point,remote,*keys,*theme);break;
        case 17:I::stepper(*static_cast<UI::Stepper*>(object),point,remote,*keys);break;
        case 18:I::tabs(*static_cast<UI::Tabs*>(object),point,remote,*keys,runtime->capture);break;
        case 19:I::help(*static_cast<UI::Help*>(object),point,remote);break;
        case 20:I::dropdown(*static_cast<UI::Dropdown*>(object),point,remote,*keys,runtime->capture,*theme);break;
        case 21:I::color_select(*static_cast<UI::ColorSelect*>(object),point,remote,*keys,runtime->capture,*theme);break;
        case 22:I::key_bind(*static_cast<UI::KeyBind*>(object),point,remote,*keys,*runtime,*theme);break;
        case 23:I::input(*static_cast<UI::Input*>(object),point,remote,*keys,*theme,*platform);break;
        case 24:I::window(*static_cast<UI::Window*>(object),point,remote,*keys,*runtime,*theme,*platform);break;
        case 25:I::dispatch(static_cast<UI::Node*>(object),point,remote,*keys,*runtime,*theme,*platform);break;
        default:return -999;
    }
    return 0;
}
