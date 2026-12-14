#pragma once
#include "../device_kmnet/device_kmnet.hpp"
namespace neptune::devices::dhz {
struct State {
    std::int32_t shift=0;                  // 28E190
    std::int32_t length=0;                 // 28E194
    std::array<std::uint8_t,64> plain{};    // 28E1A0
};
// AC2C. Signed remainder and low-byte truncation preserve negative keys.
void transform(const void*,std::int32_t,void*,std::int32_t shift);
std::int32_t parse_reply(const State&,const std::uint8_t*,std::int32_t); // 83CC
struct Context {
    Runtime& runtime;Exchange& exchange;State& protocol;const Counter& clock;
    const Environment& environment;
    DatagramApi datagram{};
    decltype(&::sendto) send=&::sendto;
    std::array<char,16> saved_ip{};
    std::array<char,6> saved_port{};
    std::array<char,9> saved_password{};
};
std::int32_t check(Context&,std::uint8_t);
std::int32_t left(Context&,std::uint8_t);       // AEC0
std::int32_t lock_left(Context&,std::uint8_t);  // AF24
std::int32_t move(Context&,std::int16_t,std::int16_t); // AF88
std::int32_t right(Context&,std::uint8_t);      // AFDC
std::int32_t wheel(Context&,std::int16_t);      // B040
std::int32_t connect(Context&,const char*,const char*,const char*); // ACA8
std::int32_t reconnect(Context&);              // B090
bool uses_dispatch(const Context&);
}
