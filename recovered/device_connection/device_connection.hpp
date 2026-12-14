#pragma once
#include "../device_movement/device_movement.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
namespace neptune::devices {
struct ConnectionFields {
    std::array<char16_t,16> ip{};
    std::array<char16_t,6> port{};
    std::array<char16_t,9> uuid{};
};
static_assert(sizeof(ConnectionFields)==62);
struct ConnectionSettings {
    std::uint8_t first_load=1;                 // 209458
    std::array<std::uint8_t,33> saved{};       // 28E208, header + IP/port/UUID
    ConnectionFields fields;                 // 28E230 / 28E250 / 28E25C
};
struct ConnectionEnvironment {
    void* user;
    bool(*read_setting)(void*,const char*,void*,std::uint32_t,bool);
    std::uintptr_t(*launch_connect)(void*,std::uint8_t);
};
// Original bounded configuration contract: strings terminate within their
// respective fields. A signed-negative byte skips its following byte too.
// Skipped bytes may not jump over the only terminator into an unrelated field.
void fields_from_saved(ConnectionSettings&);
void saved_from_fields(ConnectionSettings&);
// B378. Does not replace the protected 8694 connection worker with a success.
// The caller must supply that real worker to launch_connect.
void request_connection(Runtime&,ConnectionSettings&,const Environment&,const ConnectionEnvironment&);
}
