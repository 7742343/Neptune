#include "ui_overlays.hpp"
#include <cstring>
namespace UI=neptune::ui;
extern "C" __declspec(dllexport) void overlay_probe(unsigned mode,void* object,const char16_t* text,std::uint64_t bits,std::int32_t selection,const UI::Theme* t,const UI::Drawing* d,const UI::overlays::Metrics* m){
    UI::Point p;std::memcpy(&p,&bits,8);
    switch(mode){
        case 0:UI::overlays::popup(*static_cast<UI::Popup*>(object),*t,*d);break;
        case 1:UI::overlays::palette(selection,p,*t,*d);break;
        case 2:UI::overlays::hint(*static_cast<UI::Window*>(object),text,p,*t,*d,*m);break;
        case 3:UI::overlays::cursor(p,selection!=0,*t,*d);break;
        case 4:UI::overlays::post_draw(*static_cast<UI::Window*>(object),selection!=0,*t,*d,*m);break;
    }
}
