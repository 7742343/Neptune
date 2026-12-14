#pragma once
#include "../device_serial/device_serial.hpp"
namespace neptune::devices::serial_command {
// Both original ASCII families use the same wire commands. BA50..BAC4 keep
// waiting for the reply; C338..C54B clear that state only after successful I/O.
enum class ReplyMode { wait, discard_after_send };
struct Sender {
    Transport& transport; Exchange& exchange; const Counter& clock;
    SerialApi api{};
    std::int32_t send(const void*,std::uint32_t) const;
};
std::int32_t left(std::uint8_t,ReplyMode,const Sender&);   // BA50 / C338
std::int32_t lock_left(std::uint8_t,ReplyMode,const Sender&); // BA70 / C3C8
std::int32_t move(std::int16_t,std::int16_t,ReplyMode,const Sender&); // BA90 / C3FC
std::int32_t right(std::uint8_t,ReplyMode,const Sender&);  // BAA4 / C49C
std::int32_t wheel(std::int16_t,ReplyMode,const Sender&);  // BAC4 / C528
struct BinaryState { std::uint8_t buttons=0; }; // 28DC91
std::int32_t binary_left(BinaryState&,std::uint8_t,const Sender&); // C36C
std::int32_t binary_right(BinaryState&,std::uint8_t,const Sender&); // C4D0
std::int32_t binary_move(const BinaryState&,std::int16_t,std::int16_t,const Sender&); // C424
std::int32_t binary_wheel(const BinaryState&,std::int16_t,const Sender&); // C54C
std::int32_t configure(std::uint32_t,const Sender&); // BA28
// Original local device reply validation. These are not authorization checks.
std::int32_t parse_exact(const std::uint8_t*,std::int32_t,const std::uint8_t*,std::int32_t); // 83CC
std::int32_t parse_status(const std::uint8_t*); // 8400
std::int32_t parse_prompt(const std::uint8_t*,std::int32_t); // 8438
}
