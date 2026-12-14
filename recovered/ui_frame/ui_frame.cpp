#include "ui_frame.hpp"
#include <cstring>
namespace neptune::ui::frame {
namespace {
std::int32_t subtract(std::int32_t a,std::int32_t b){const auto bits=std::uint32_t(a)-std::uint32_t(b);std::int32_t result;std::memcpy(&result,&bits,4);return result;}
}
void update(Window& w,const Settings& settings,interaction::Keys& keys,interaction::Runtime& runtime,const Theme& theme,const Drawing& drawing,WindowStatus& status,const Synchronization& sync,const overlays::Metrics& metrics,const interaction::Platform& platform,const System& api){
    if(api.iconic(api.user)){api.sleep(api.user,15);return;}
    w.pressed_label=nullptr;w.hovered_label=nullptr;
    w.hovered_popup.options=nullptr;w.pressed_popup.options=nullptr;
    w.hovered_popup.rows=1;w.hovered_popup.columns=1;w.hovered_popup.last_rows=0;
    w.pressed_popup.rows=1;w.pressed_popup.columns=1;w.pressed_popup.last_rows=0;
    w.hovered_color=static_cast<std::uint32_t>(-3);w.pressed_color=static_cast<std::uint32_t>(-3);
    render(&w.node,{0.0f,0.0f},theme,drawing,status,sync);
    const Point remote{float(settings.target_mouse.x)*settings.scale.x-float(subtract(runtime.viewport[0],settings.target_origin.x)),float(settings.target_mouse.y)*settings.scale.y-float(subtract(runtime.viewport[1],settings.target_origin.y))};
    interaction::dispatch(&w.node,remote,true,keys,runtime,theme,platform);
    // Original GetCursorPos result is not tested. Successful Win32 operation supplies POINT.
    PointI local;api.cursor(api.user,&local);
    if(settings.local_mode_a||runtime.native_window||settings.local_mode_b||api.foreground(api.user)){
        interaction::dispatch(&w.node,{float(subtract(local.x,runtime.viewport[0])),float(subtract(local.y,runtime.viewport[1]))},false,keys,runtime,theme,platform);
    }
    overlays::post_draw(w,settings.animated_cursor!=0,theme,drawing,metrics);
}
}
