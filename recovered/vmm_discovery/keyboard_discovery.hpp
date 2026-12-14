#pragma once
#include "module_presets.hpp"
namespace neptune::vmm_discovery {
struct KeyboardState {
    std::int32_t build;             // 5EB128; the original comparisons are signed
    std::uint32_t features;         // Bit view of shared 5EB12C address/PID mixing word, not a separate flags owner.
    std::uint64_t session_base;     // 5EB348
    std::uint32_t unknown_timestamp[2]; //5EB388/38C
    std::uint32_t reported_timestamp[2];//5EB7E0/7E4
    std::uint8_t cache_enabled;     //5EB11F
};
struct KeyboardEnvironment {
    Memory memory;
    std::int32_t (*module)(memory::Handle,std::uint32_t,const char*,void**,std::uint32_t);
    std::int32_t (*exports)(memory::Handle,std::uint32_t,const char*,void**);
    std::int32_t (*imports)(memory::Handle,std::uint32_t,const char*,void**);
    void (*free_map)(void*);
    void* context;
    void* (*allocate)(void*,std::uint32_t);
    void (*release)(void*,void*);
    void (*log_preset)(void*,const char* module,std::uint32_t timestamp,
                       std::uint32_t offset,bool relative,std::int32_t build);
    recovered::StartupEnvironment registry;
};
// C9AE0 and the complete local BA7BC/C2264/E7578 paths.
// Verified in EB2 against original instructions: 218 scenarios, zero differences
// in return, output, timestamp state, API order, allocations and releases.
// Does not connect to an authentication server or replace the original VMM/LC DLL.
bool discover_keyboard_bitmap(std::uint64_t& output,KeyboardState&,const KeyboardEnvironment&);
}
