#pragma once
#include "cursor_discovery.hpp"
#include "display_discovery.hpp"
#include "../display_runtime/remote_rectangle.hpp"

namespace neptune::vmm_discovery {
struct DiscoveryTimestamps {
    std::uint32_t unknown[2]{},reported[2]{};
};
// State not already owned by render/peripheral initialization. The three
// timestamp pairs are separate; build/session/cache/mixing are shared views.
struct InitializationState {
    SharedData shared{};
    KernelOffsets offsets{};
    std::uint64_t system_head=0,session_base=0;
    std::uint32_t session_id=0;
    std::uint16_t process_counter=0;
    std::uint8_t cache_enabled=0;
    DiscoveryTimestamps timestamps[3]{};
};
struct InitializationView {
    memory::Handle& handle;             //28F038
    std::uint32_t& pid;                 //5EB124
    std::uint8_t& ready;                //5EB11D, shared render timing flag
    const std::uint32_t& mixing_word;   //5EB12C, not SharedData::feature_2e8
    std::uint64_t& keyboard;            //5EAF90
    std::uint64_t& cursor;              //5EAF98
    display::RectangleSource& display; //5EAFA0/A8/AC/B0
    memory::Scatter& scatter;          //5EAFB8
    RECT& rectangle;                   //2E87A8
    const char* process_name;           //28EFF8 basename
};
struct InitializationEnvironment {
    KeyboardEnvironment discovery;
    ProcessInformation information;
    memory::Refresh refresh;
    memory::System scatter;
    display::MemReadEx rectangle_read;
    decltype(&GetCurrentProcessId) current_pid;
    decltype(&Sleep) sleep;
    void (*log_cursor)(void*,const char*,std::uint32_t,std::uint32_t,bool,bool,std::int32_t);
    void (*log_display)(void*,const char*,std::uint32_t,std::uint32_t,bool,bool,std::int32_t);
};
// Complete E9AA0 orchestration. Production calls recovered implementations;
// there is no runtime helper override, original-image call or success stub.
std::int32_t initialize(InitializationView,InitializationState&,const InitializationEnvironment&);
}
