#pragma once
#include "../ui_interaction/ui_interaction.hpp"
#include "../ui_overlays/ui_overlays.hpp"
namespace neptune::ui::frame {
struct PointI {std::int32_t x,y;};
struct Settings {
    PointI target_mouse;
    Point scale;
    PointI target_origin;
    std::uint8_t local_mode_a,local_mode_b,animated_cursor,reserved;
};
struct System {
    void* user;
    bool(*iconic)(void*);
    void(*sleep)(void*,std::uint32_t);
    bool(*cursor)(void*,PointI*);
    bool(*foreground)(void*);
};
System windows_system(void* hwnd);
// 797AC: original render -> device input -> local input -> floating overlay order.
void update(Window&,const Settings&,interaction::Keys&,interaction::Runtime&,
            const Theme&,const Drawing&,WindowStatus&,const Synchronization&,
            const overlays::Metrics&,const interaction::Platform&,const System&);
}
