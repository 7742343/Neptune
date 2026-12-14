#pragma once
#include "../device_connection/device_connection.hpp"
namespace neptune::devices::history {
std::uint8_t ipv4(const char*); // B5334: original narrow validator
std::uint8_t port(const char*); // B5584: original narrow validator
int compare_serial_names(const void*,const void*); // 8380, atoi(path+7)
struct Io {
    void* user;
    bool(*read)(void*,const char*,void*,std::uint32_t,bool);
    bool(*write)(void*,const char*,const void*,std::uint32_t);
    std::int32_t(*connect)(void*,const char*,const char*,const char*);
};
// Original stack tails after string terminators are not initialized. Supply
// them explicitly for byte-level comparisons; they do not define credentials.
// Valid strings terminate inside the original 16/6/9 byte fields.
struct Scratch {
    std::array<std::uint8_t,33> from_registry;
    std::array<std::uint8_t,33> pending_write;
};
// 8484. The original unused first parameter is omitted. Every nonnegative
// device-connect result is accepted; registry-write failure is ignored.
bool try_endpoint(ConnectionSettings&,const Io&,const char* history_key,
                  const char* ip,const char* port,const char* credential,Scratch&);
}
