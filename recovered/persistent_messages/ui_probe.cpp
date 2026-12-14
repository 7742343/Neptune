#include "message_ui.hpp"
extern "C" __declspec(dllexport) void message_ui_probe(neptune::messages::State* state,const neptune::messages::Api* api,
    const neptune::ui::frame::Settings* settings,const neptune::ui::frame::System* system,
    neptune::ui::interaction::Keys* keys,const neptune::ui::Theme* theme,const neptune::ui::Drawing* drawing,
    std::int32_t language,std::uint8_t blocked){
    neptune::messages::render(*state,*api,*settings,*system,*keys,*theme,*drawing,language,blocked);
}
