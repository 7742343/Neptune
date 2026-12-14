#pragma once
#include "../position_sharing_init/position_sharing_init.hpp"

namespace neptune::position_sharing {
inline constexpr std::uintptr_t original_publication_rva=0x29F990;
using StatusPointers=std::array<const char16_t*,13>;
using StatusBuffers=std::array<std::array<std::array<char16_t,128>,2>,13>;

// Same three pointer tables, padding, double buffers and selector as the
// native publisher. Pointers refer into this owner; keep its address stable.
struct alignas(8) TextPublication {
    StatusPointers status{};                    // 29F990
    std::array<std::uint8_t,8> reserved_0068{};
    StatusPointers traffic{};                   // 29FA00
    std::array<std::uint8_t,8> reserved_00D8{};
    StatusPointers speed{};                     // 29FA70
    std::array<std::uint8_t,8> reserved_0148{};
    StatusBuffers status_buffers{};             // 29FAE0
    StatusBuffers traffic_buffers{};            // 2A14E0
    StatusBuffers speed_buffers{};              // 2A2EE0
    std::uint32_t buffer_index=0;                // 2A48E0, original domain 0/1
    std::array<std::uint8_t,4> reserved_4F54{};
};
static_assert(sizeof(TextPublication)==0x4F58);
static_assert(offsetof(TextPublication,traffic)==0x70);
static_assert(offsetof(TextPublication,speed)==0xE0);
static_assert(offsetof(TextPublication,status_buffers)==0x150);
static_assert(offsetof(TextPublication,traffic_buffers)==0x1B50);
static_assert(offsetof(TextPublication,speed_buffers)==0x3550);
static_assert(offsetof(TextPublication,buffer_index)==0x4F50);
struct UiState {
    TextPublication text;
    std::uint8_t connected=0;                    // 28F153, outside State
};
struct UiBindings {
    std::uint8_t* connected;
    const char16_t** status;
    const char16_t** traffic;
    const char16_t** speed;
};
UiBindings bindings(UiState&) noexcept;
// Complete native 1EC14. Does not connect, authenticate or manufacture input.
// Returns the previous speed pointer for language 12, like the final XCHG.
const char16_t* publish_status(UiSource&,UiState&);
// Complete native 10278, preserving signed thresholds and truncation.
void format_byte_rate(char16_t*,std::int32_t);
}
