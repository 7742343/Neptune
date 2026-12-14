#pragma once
#include "../device_kmnet/device_kmnet.hpp"
#include "../device_host_info/device_host_info.hpp"
namespace neptune::devices::network_link {
struct Topology {
    decltype(&host_info::adapter_for_ipv4) adapter=&host_info::adapter_for_ipv4;
    decltype(&host_info::udp_owner) owner=&host_info::udp_owner;
    decltype(&host_info::process_matches) matches=&host_info::process_matches;
    decltype(&neptune::recovered::find_process_id_by_name_hash_inferred) find=&neptune::recovered::find_process_id_by_name_hash_inferred;
};
struct Context {
    Runtime& runtime; Exchange& exchange; kmnet::State& protocol; const Counter& clock;
    const Environment& environment;
    host_info::Api host; neptune::recovered::ProcessLookupEnvironment processes;
    void* message_user;
    void(*persistent_message)(void*,std::uint8_t,const char16_t*); // A918C consumer
    const std::uint8_t* notification_pending; // live 2E81F0, read at use
    DatagramApi datagram{};
    decltype(&::sendto) send=&::sendto;
    Topology topology{};
    // The connection worker owns these caches; BAF8 itself does not overwrite them.
    std::array<char,16> saved_ip{};
    std::array<char,6> saved_port{};
    std::array<char,9> saved_uuid{};
};
std::int32_t connect(Context&,const char* ip,const char* port,const char* uuid); // BAF8
std::int32_t reconnect(Context&); // C310
bool uses_network_dispatch(const Context&);
}
