#pragma once
#include "../device_enumeration/device_enumeration.hpp"
#include "../device_serial_commands/device_serial_commands.hpp"
namespace neptune::devices::serial_link {
enum class Dispatch { none, ascii_wait, ascii_discard, binary };
struct Context {
    Runtime& runtime;
    Exchange& exchange;
    SerialState& io;
    const Counter& clock;
    const Environment& environment;
    void* message_user;
    void(*persistent_message)(void*,std::uint8_t,const char16_t*);
    const std::uint8_t* notification_pending;
    SerialApi api{};
    enumeration::Api enumeration{};
    decltype(&open_serial) open=&open_serial;
    std::array<char,16> saved_path{}; // 28DC98
    std::uint32_t saved_baud=0;       // 28DCA8
    std::int32_t saved_overlapped=0;  // 28DCAC
    std::int64_t saved_interval=0;    // 28DCB0
    serial_command::BinaryState binary;
    Dispatch dispatch=Dispatch::none;
    bool lock_enabled=false,wheel_enabled=false;
};
// Independently implemented candidate 976C. See verification/coverage before
// treating a path as recovered; this is not the complete application.
std::int32_t connect(Context&);
std::int32_t reconnect(Context&); // A8D4
// Semantic identities for ABI/state comparison, never executable addresses.
std::array<std::uint32_t,7> dispatch_identity(const Context&);
}
