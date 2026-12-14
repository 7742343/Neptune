#include "menu_binding.hpp"

namespace neptune::application {
namespace {
template<class T>void* bounded(T& value,std::size_t width) noexcept {
    return width<=sizeof(value)?static_cast<void*>(&value):nullptr;
}
}
MenuBinding::MenuBinding(Owner& application,position_sharing::UiSource& sharing)
    :application_(application),sharing_(sharing){refresh_sharing_status();}
void MenuBinding::refresh_sharing_status(){position_sharing::publish_status(sharing_,sharing_ui_);}
void* MenuBinding::field(std::uint32_t rva,std::size_t width) noexcept {
    if(auto* result=web_radar::menu_field(application_.radar,rva,width))return result;
    switch(rva){
    case 0x28f153:return bounded(sharing_ui_.connected,width);
    case 0x29f990:return bounded(sharing_ui_.text.status,width);
    case 0x29fa00:return bounded(sharing_ui_.text.traffic,width);
    case 0x29fa70:return bounded(sharing_ui_.text.speed,width);
    default:return nullptr;
    }
}
void* MenuBinding::resolve(void* owner,std::uint32_t rva,std::size_t width){
    return static_cast<MenuBinding*>(owner)->field(rva,width);
}
void MenuBinding::toggle(void* owner){
    static_cast<MenuBinding*>(owner)->application_.web_radar_runtime().toggle();
}
void MenuBinding::bind(render_runtime::Boundaries& environment) noexcept {
    environment.additional_fields={this,resolve};
    environment.sharing_toggle=toggle;
}
}
