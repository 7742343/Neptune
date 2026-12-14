#pragma once
#include "../device_nbnet/device_nbnet.hpp"
#include "../device_host_info/device_host_info.hpp"
namespace neptune::devices::nbnet_link {
struct Context {
    Runtime& runtime;
    Exchange& exchange;
    nbnet::State& protocol;
    const Counter& clock;
    const Environment& environment;
    const std::array<std::uint8_t,16>& iv;
    host_info::Api host;
    void* message_user;
    void(*persistent_message)(void*,std::uint8_t,const char16_t*);
    const std::uint8_t* notification_pending;
    DatagramApi datagram{};
    decltype(&::sendto) send=&::sendto;
    decltype(&host_info::adapter_for_ipv4) adapter=&host_info::adapter_for_ipv4;
    // Owned by the original connection worker, not changed by 8FB4.
    std::array<char,16> saved_ip{};
    std::array<char,6> saved_port{};
    std::array<char,9> saved_password{};
};
std::int32_t connect(Context&,const char* ip,const char* port,const char* password); // 8FB4
std::int32_t reconnect(Context&); // 93D4
bool uses_nbnet_dispatch(const Context&);
}
