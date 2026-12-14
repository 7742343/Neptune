#pragma once
#include "keyboard_discovery.hpp"
namespace neptune::vmm_discovery {
// Unknown/report pairs are 5EB398/39C and 5EB7F0/7F4 respectively.
// Build, mixing word, session and cache flag are views of shared application state.
using DisplayState=KeyboardState;
struct DisplayEnvironment {
    KeyboardEnvironment calls;
    void (*log_display)(void*,const char*,std::uint32_t,std::uint32_t,bool,bool,std::int32_t);
};
struct DisplayPattern {std::uint8_t length;std::uint64_t mask;std::uint8_t bytes[64];};
extern const DisplayPattern legacy_display_patterns[33];
extern const DisplayPattern session_display_base_patterns[6],session_display_full_patterns[6];
extern const ModulePreset display_base_presets[754],display_full_presets[613];
extern const std::uint8_t display_rip_prefix[3],display_session_prefix[4],display_session_load[3];
extern const std::uint8_t display_session_return[5],display_hdev_return[4],display_hdev_load[3];
// DC098/C0574/C7740/E7A78. Outputs bind directly to display::RectangleSource
// root/offset fields at application assembly; no independent permanent copy.
// EB2 original-instruction comparison: 246 cases, 3,797 events, zero differences.
bool discover_display(std::uint64_t& root,std::int32_t& first_offset,
    std::int32_t& optional_offset,std::int32_t& rectangle_offset,
    DisplayState&,const DisplayEnvironment&);
}
