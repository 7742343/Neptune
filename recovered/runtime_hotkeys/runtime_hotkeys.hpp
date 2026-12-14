#pragma once
#include "../menu_settings/menu_settings.hpp"
#include "../ui_interaction/ui_interaction.hpp"
namespace neptune::hotkeys {
struct State {
    std::uint8_t menu_rebinding,exit_rebinding,menu_held,menu_visible;
    std::uint8_t exit_requested,escape_blocked;
    std::uint64_t exit_released_at;
    std::uint64_t menu_hold_started,exit_hold_started,escape_hold_started;
};
// Non-owning production bindings. The menu and exit bytes are the same objects
// used by interaction::Runtime and the render-window message consumer.
struct View {
    std::uint8_t &menu_rebinding,&exit_rebinding,&menu_held,&menu_visible;
    std::uint8_t &exit_requested,&escape_blocked;
    std::uint64_t &exit_released_at,&menu_hold_started,&exit_hold_started,&escape_hold_started;
};
inline View view(State& s) noexcept {
    return {s.menu_rebinding,s.exit_rebinding,s.menu_held,s.menu_visible,
        s.exit_requested,s.escape_blocked,s.exit_released_at,s.menu_hold_started,
        s.exit_hold_started,s.escape_hold_started};
}
struct Clock {void* user;std::uint64_t(*milliseconds)(void*);};
Clock windows_clock() noexcept;
// A461C inline [A5396,A5525). Uses original local/device combined-key logic.
// Binding change latches are the exact flags written by menu_settings::update.
void update(settings::State&,State&,ui::interaction::Keys&,std::uint64_t now,const Clock&);
void update(settings::State&,View,ui::interaction::Keys&,std::uint64_t now,const Clock&);
}
