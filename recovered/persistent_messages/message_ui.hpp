#pragma once
#include "persistent_messages.hpp"
#include "../ui_frame/ui_frame.hpp"
namespace neptune::messages {
std::uint64_t measure_lines(const char16_t*,float,float&,const ui::Drawing&); // A8FF4
// Original A9254. Only the front node is rendered per frame. Callbacks execute
// after releasing the original message critical section, never while locked.
void render(State&,const Api&,const ui::frame::Settings&,const ui::frame::System&,
            ui::interaction::Keys&,const ui::Theme&,const ui::Drawing&,
            std::int32_t language,std::uint8_t escape_blocked);
void render(View,const Api&,const ui::frame::Settings&,const ui::frame::System&,
            ui::interaction::Keys&,const ui::Theme&,const ui::Drawing&,
            std::int32_t language,std::uint8_t escape_blocked);
}
