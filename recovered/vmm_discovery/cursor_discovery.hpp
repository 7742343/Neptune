#pragma once
#include "keyboard_discovery.hpp"
namespace neptune::vmm_discovery {
// Same state layout as keyboard discovery, but separate unknown/reported pairs:
// 5EB390/394 and 5EB7E8/7EC. Build/features/session/cache share their real owner.
using CursorState=KeyboardState;
struct CursorEnvironment {
    KeyboardEnvironment calls;
    void (*log_cursor)(void*,const char*,std::uint32_t,std::uint32_t,bool,bool,std::int32_t);
};
struct CursorPattern {std::uint8_t length;std::uint64_t mask;std::uint8_t bytes[51];};
extern const CursorPattern legacy_cursor_patterns[31];
extern const CursorPattern session_cursor_base_patterns[5];
extern const CursorPattern session_cursor_full_patterns[9];
extern const ModulePreset cursor_base_presets[549]; //1F2930
extern const ModulePreset cursor_full_presets[613]; //1F42F0
// D2CB4 / BEE1C / C4C78 / E79E0. Literal matching data, no machine-code execution.
// Candidate status is tracked by the EB2 differential report.
bool discover_cursor_position(std::uint64_t&,CursorState&,const CursorEnvironment&);
}
