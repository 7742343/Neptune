#pragma once
#include "../device_movement/device_movement.hpp"
#include <ws2tcpip.h>
#include <array>
#include <cstdlib>
namespace neptune::devices {
struct Counter {
    std::int64_t ticks_per_ms=10000;
    decltype(&::QueryPerformanceCounter) query=&::QueryPerformanceCounter;
    std::int64_t now() const; // B270C: signed (QPC*10000 modulo 2^64)/divisor
};
struct Exchange {
    std::uint8_t awaiting_reply=0;          // 28DC86
    std::int64_t sent_at=0,interval=0;      // 28DCF8 / 28DD00
    std::int32_t received=0;               // 28DD08
    std::array<std::uint8_t,1024> bytes{};  // 28DD10
    sockaddr_in destination{},source{};   // 28E110 / 28E120
};
struct DatagramApi {
    decltype(&::WSAStartup) startup=&::WSAStartup;
    decltype(&::socket) socket=&::socket;
    decltype(&::ioctlsocket) ioctl=&::ioctlsocket;
    decltype(&::InetPtonA) pton=&::InetPtonA;
    decltype(&std::atoi) parse_port=&std::atoi;
    decltype(&::htons) to_network=&::htons;
    decltype(&::recvfrom) receive=&::recvfrom;
    decltype(&::WSAGetLastError) last_error=&::WSAGetLastError;
};
using ReplyParser=std::int32_t(*)(void*,const std::uint8_t*,std::int32_t);
// Real nonblocking UDP Winsock initialization. Original failure ownership is
// retained: this routine does not close a socket on failure; its caller does.
std::int32_t open_datagram(Transport&,Exchange&,const char* ip,const char* port,const DatagramApi& = {}); // B0B8
// Original B248. Parser 0 and positive values both accept a received datagram;
// negative values reject it. Empty datagrams take the original error path.
std::int32_t poll_datagram(Transport&,Exchange&,const Counter&,std::uint8_t wait,ReplyParser,void*,const DatagramApi& = {});
}
