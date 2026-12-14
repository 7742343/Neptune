#pragma once
#include "../device_network_history/device_network_history.hpp"
#include "../device_network_link/device_network_link.hpp"
#include "../device_nbnet_link/device_nbnet_link.hpp"
#include "../device_dhz/device_dhz.hpp"
#include "../device_serial_link/device_serial_link.hpp"
namespace neptune::devices::coordinator {
struct Store {
    void* user;
    bool(*read)(void*,const char*,void*,std::uint32_t,bool);
    bool(*write)(void*,const char*,const void*,std::uint32_t);
    bool(*erase)(void*,const char*);
};
// Production defaults invoke the recovered transports, not result models.
// Function boundaries can be supplied explicitly by the private differential test.
struct ConnectFunctions {
    decltype(&network_link::connect) network=&network_link::connect;
    decltype(&nbnet_link::connect) nbnet=&nbnet_link::connect;
    decltype(&dhz::connect) dhz=&dhz::connect;
    decltype(&serial_link::connect) serial=&serial_link::connect;
};
struct Scratch {
    std::array<std::uint8_t,33> legacy{},existing{};
    network_history::Scratch network{};
    history::Scratch nbnet{},dhz{};
};
struct Context {
    Runtime& runtime;ConnectionSettings& settings;const Environment& environment;
    Store store;
    network_link::Context& network;
    nbnet_link::Context& nbnet;
    dhz::Context& dhz;
    serial_link::Context& serial;
    Scratch scratch{};
    ConnectFunctions connect{};
};
// 8694: current endpoint/history fallback, serial discovery, persisted choice,
// initial-load retries, and lock release. All local device checks are retained.
std::uint32_t run(Context&,std::uint8_t initial_load);
}
