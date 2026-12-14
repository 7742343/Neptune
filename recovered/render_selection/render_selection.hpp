#pragma once
#include "../menu_settings/menu_settings.hpp"
#include "../display_runtime/remote_rectangle.hpp"
#include "../render_options/render_options.hpp"
#include "../render_metrics/render_metrics.hpp"
#include "../ui_render/ui_render.hpp"
namespace neptune::render_selection {
struct ThemeRecord {const char16_t* native;const char16_t* fallback;std::uint32_t colors[6];};
static_assert(sizeof(ThemeRecord)==40);
// Exact reset widths from 2E87D0..2E87E8. Meanings of the three values have
// not yet been established; their original identities are retained explicitly.
struct WindowReset {std::uint16_t field_2e87d0;std::uint8_t preserved[6];std::uint64_t field_2e87d8,field_2e87e0;};
struct State {
    WindowReset reset;
    std::uint32_t language_revision;
    const ThemeRecord* active_theme;
    std::array<const char16_t*,20> theme_names;
    std::array<const char16_t*,4> monitor_names;
    float frame_interval;
};
// A471C..A4845. Counts and their backing tables must describe real original
// entries. Index clamps retain signed-16 semantics. Lock order is preserved.
void apply_visual_settings(State&,settings::State&,const ThemeRecord*,const ui::Synchronization&);
// Production alias for 28F018: increment the actual WindowStatus generation
// under the original language lock, rather than updating a later snapshot.
void apply_visual_settings(State&,settings::State&,const ThemeRecord*,const ui::Synchronization&,std::uint32_t& shared_language_revision);
// A49AD..A49ED and A4ADA..A4B51, after successful original monitor enumeration
// and sorting. Does not overwrite unused name slots or read target memory.
void select_monitor(State&,render_options::State&,const display::State&,display::ScaleState&);
// Continues through 79444 with the actual caller's VMMDLL_MemReadEx. A failed
// pointer chain follows render error 6; no synthetic full-screen substitute.
void initialize_monitor(State&,render_options::State&,const display::State&,display::ScaleState&,
                        const display::RectangleSource&,display::MemReadEx,const display::RenderFailure&);
struct StartupMonitor {
    void* user=nullptr;
    bool(*read_setting)(void*,const char*,void*,std::uint32_t,bool)=nullptr;
    decltype(&GetCursorPos) cursor=GetCursorPos;
};
// A49FA..A4AD5. login_monitor is only a persisted monitor index; this
// pre-device branch does not read target memory or change business options.
std::int32_t initialize_startup_monitor(State&,const display::State&,display::ScaleState&,
                                      const StartupMonitor&);
// Explicit binding of recovered global identities to the original UI consumer.
// Preserves the caller-owned frame time and clock divisor.
void bind_theme(ui::Theme&,const State&,const settings::State&,const render_metrics::State&,const RECT&);
}
