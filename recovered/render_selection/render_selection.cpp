#include "render_selection.hpp"
#include "../startup_flow/startup_flow.hpp"
#include <algorithm>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::render_selection {
void apply_visual_settings(State& s,settings::State& settings,const ThemeRecord* themes,const ui::Synchronization& lock,std::uint32_t& language_revision){
    s.reset.field_2e87d0=0;s.reset.field_2e87d8=0;s.reset.field_2e87e0=0;
    settings.language.current=recovered::clamp_index_bits_inferred(settings.language.current,static_cast<std::uint16_t>(settings.language.count));
    settings.language.requested=settings.language.current;
    lock.enter(lock.user);++language_revision;s.language_revision=language_revision;
    settings.language_id=static_cast<std::uint32_t>(settings.language_map[static_cast<std::int16_t>(settings.language.current)]);
    lock.leave(lock.user);
    for(int i=0;i<settings.style.count;++i)s.theme_names[i]=settings.language_id==0?themes[i].native:themes[i].fallback;
    settings.style.current=recovered::clamp_index_bits_inferred(settings.style.current,static_cast<std::uint16_t>(settings.style.count));
    settings.style.requested=settings.style.current;s.active_theme=&themes[static_cast<std::int16_t>(settings.style.current)];
    settings.menu_key.requested=settings.menu_key.current;settings.exit_key.requested=settings.exit_key.current;
}
void apply_visual_settings(State& s,settings::State& settings,const ThemeRecord* themes,const ui::Synchronization& lock){apply_visual_settings(s,settings,themes,lock,s.language_revision);}
void select_monitor(State& s,render_options::State& o,const display::State& displays,display::ScaleState& scale){
    for(int i=0;i<displays.count;++i)s.monitor_names[i]=reinterpret_cast<const char16_t*>(displays.monitors[i].name);
    o.monitor=recovered::clamp_index_bits_inferred(o.monitor,static_cast<std::uint16_t>(displays.count));o.edit_monitor=o.monitor;
    const auto& monitor=displays.monitors[static_cast<std::int16_t>(o.monitor)];scale.display_rectangle=monitor.rectangle;
    if(monitor.frequency<=144){const std::uint32_t bits=0x4787a239;std::memcpy(&s.frame_interval,&bits,4);}
    else{
        const float frequency=_mm_cvtss_f32(_mm_cvtsi64_ss(_mm_setzero_ps(),static_cast<std::int64_t>(monitor.frequency)));
        s.frame_interval=10000000.0f/frequency;
    }
}
void initialize_monitor(State& s,render_options::State& o,const display::State& displays,display::ScaleState& scale,const display::RectangleSource& source,display::MemReadEx read,const display::RenderFailure& failure){
    select_monitor(s,o,displays,scale);display::update_scale(scale,source,read,failure);
}
std::int32_t initialize_startup_monitor(State& s,const display::State& displays,display::ScaleState& scale,const StartupMonitor& api){
    for(int i=0;i<displays.count;++i)s.monitor_names[i]=reinterpret_cast<const char16_t*>(displays.monitors[i].name);
    std::int32_t selected=0;
    if(api.read_setting(api.user,"login_monitor",&selected,4,true)){
        selected=std::clamp(selected,std::int32_t{0},std::int32_t{displays.count-1});
    }else{
        POINT cursor;api.cursor(&cursor);
        for(int i=0;i<displays.count;++i){
            const auto& r=displays.monitors[i].rectangle;
            if(r.left<=cursor.x&&cursor.x<r.right&&r.top<=cursor.y&&cursor.y<r.bottom){selected=i;break;}
        }
    }
    scale.display_rectangle=displays.monitors[selected].rectangle;
    const std::uint32_t bits=0x4787a239;std::memcpy(&s.frame_interval,&bits,4);
    scale.x=1.0f;scale.y=1.0f;
    return selected;
}
void bind_theme(ui::Theme& out,const State& s,const settings::State& settings,const render_metrics::State& metrics,const RECT& rectangle){
    std::copy_n(s.active_theme->colors,6,out.colors);
    out.line_height=metrics.line_heights[1];out.text_size=metrics.font_sizes[1];out.row_height=metrics.line_heights[2];
    std::memcpy(&out.preset_index,&settings.language_id,4);
    out.viewport[0]=rectangle.left;out.viewport[1]=rectangle.top;out.viewport[2]=rectangle.right;out.viewport[3]=rectangle.bottom;
}
}
