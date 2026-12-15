#pragma once
#include "preferences.hpp"
#include "../display_runtime/display_runtime.hpp"
#include "../object_name_cache/object_name_cache.hpp"
namespace neptune::settings {
struct Controls {std::uint8_t& menu_changed;std::uint8_t& exit_changed;};
struct Environment {
    void* user;
    bool (*write_registry)(void*,const char*,const void*,std::uint32_t);
    void (*toast)(void*,const char16_t*,const std::uint64_t*);
    void (*popup)(void*,std::uint32_t,const char16_t*,const std::uint64_t*);
    display::ThreadSystem threads;
};
// These are format/input restrictions, not licensing checks.
bool invalid_hotkey(std::uint16_t) noexcept;
// 7A0CC. Returns true for the original rebuild path. Language/style changes
// return early, so hotkeys and force_rebuild are consumed on a later frame.
bool update(State&,Controls,display::Producer&,object_names::Cache& mode1,
            object_names::Cache& mode2,const font::RasterMemory&,const Environment&);
// Bind the original menu to these live values, not copied UI test inputs.
void* menu_field(State&,std::uint32_t rva,std::size_t width) noexcept;
}
