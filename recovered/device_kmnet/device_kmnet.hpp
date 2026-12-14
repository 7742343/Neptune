#pragma once
#include "../device_datagram/device_datagram.hpp"
namespace neptune::devices::kmnet {
struct Packet {
    std::uint32_t uuid=0,argument=0,sequence=0,command=0;
    std::uint32_t buttons=0;
    std::int32_t x=0,y=0,wheel=0;
    std::array<std::uint32_t,10> reserved{};
};
static_assert(sizeof(Packet)==72);
struct State {Packet packet;std::uint32_t mask=0;};
struct Sender {
    Transport& transport;Exchange& exchange;const Counter& clock;
    decltype(&::sendto) send=&::sendto;
    std::int32_t transmit(const void*,std::int32_t)const; // AB9C
};
std::uint32_t parse_hex(const char*,std::uint64_t limit=0); // B1F28; prefix counts toward limit
std::int32_t parse_reply(const State&,const void*,std::int32_t); // 8454
std::int32_t check(State&,Transport&,Exchange&,const Counter&,std::uint8_t,const DatagramApi& = {}); // C14C
std::int32_t initialize(State&,const char*,const Sender&); // C158
std::int32_t set_button0(State&,std::uint8_t,const Sender&); // C1A4
std::int32_t set_mask0(State&,std::uint8_t,const Sender&); // C1E0
std::int32_t move(State&,std::uint16_t,std::uint16_t,const Sender&); // C220
std::int32_t set_button1(State&,std::uint8_t,const Sender&); // C268
std::int32_t set_argument(State&,std::uint32_t,std::uint32_t,const Sender&); // C2A4
std::int32_t wheel(State&,std::uint16_t,const Sender&); // C2D0
std::int32_t query(State&,const Sender&); // BAD4
}
