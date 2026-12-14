#pragma once
#include "../device_datagram/device_datagram.hpp"
#include "../process_lookup/process_lookup.hpp"
#include "../process_lookup/win32_process_lookup.hpp"
#include <iphlpapi.h>
namespace neptune::devices::host_info {
struct Api {
    void* memory_context;
    void*(*allocate)(void*,std::uint32_t);
    void(*release)(void*,void*);
    decltype(&::InetPtonA) pton=&::InetPtonA;
    decltype(&::GetAdaptersAddresses) adapters=&::GetAdaptersAddresses;
    decltype(&::GetExtendedUdpTable) udp_table=&::GetExtendedUdpTable;
    decltype(&::htonl) network32=&::htonl;
    decltype(&::htons) network16=&::htons;
    decltype(&::WideCharToMultiByte) narrow=&::WideCharToMultiByte;
};
// B1AB0. speed is a required output on the original valid-input path. Invalid
// ip/output/capacity return false without touching either output. Prefix zero
// retains x86's masked shift count rather than imposing a different netmask.
bool adapter_for_ipv4(const char* ip,char* description,std::uint32_t capacity,std::uint64_t* speed,const Api&);
// B1CB8. Only exact IPv4 address or the original 127.0.0.1/0.0.0.0 pair matches.
std::uint32_t udp_owner(const char* ip,std::uint16_t port,const Api&);
// B51C4. Hash zero is a wildcard after PID equality, unlike B5288.
bool process_matches(std::uint32_t pid,std::uint32_t name_hash,const neptune::recovered::ProcessLookupEnvironment&);
}
