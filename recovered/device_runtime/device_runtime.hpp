#pragma once
#include "../device_coordinator/device_coordinator.hpp"

namespace neptune::devices::native_runtime {
struct Inputs {
    const std::uint32_t& language;             // Original live 28EFF4.
    const std::uint8_t& notification_pending;  // Original live 2E81F0.
    const std::array<std::uint8_t,16>& iv;       // Original startup-owned 28EFE0.
    std::int64_t ticks_per_ms;
    host_info::Api host;
    recovered::ProcessLookupEnvironment processes;
    coordinator::Store store;
    void* notification_user;
    void(*toast)(void*,const char16_t*,const std::uint64_t*,std::uint32_t);
    void(*message)(void*,std::uint8_t,const char16_t*);
};

// Process-lifetime owner of the original device globals and detached worker
// contexts. No DLL replacement, device simulation, auth or server is supplied.
// Keep this owner and the referenced Inputs fields alive through CAA4 exit.
class Owner {
public:
    explicit Owner(const Inputs&);
    Owner(const Owner&)=delete;
    Owner& operator=(const Owner&)=delete;
    Owner(Owner&&)=delete;
    Owner& operator=(Owner&&)=delete;
    Runtime& state() noexcept {return runtime_;}
    ConnectionSettings& settings() noexcept {return settings_;}
    const Environment& environment() const noexcept {return environment_;}
    ConnectionEnvironment connection_environment() noexcept;
    void connect(); // Original B378 -> CreateThread -> recovered 8694.
    void test_movement(); // Original B69C -> CreateThread -> recovered 892C.

private:
    Inputs inputs_;
    Runtime runtime_{};
    ConnectionSettings settings_{};
    Exchange exchange_{};
    Counter clock_;
    kmnet::State kmnet_{};
    nbnet::State nbnet_{};
    dhz::State dhz_{};
    SerialState serial_{};
    Environment environment_;
    network_link::Context network_context_;
    nbnet_link::Context nbnet_context_;
    dhz::Context dhz_context_;
    serial_link::Context serial_context_;
    coordinator::Context coordinator_;
    // B378/B69C testing_lock and B8EC reconnecting serialize these handoffs.
    // Entry functions copy handoff values before the recovered body can clear
    // its original lock. No extra failure recovery changes the original flags.
    std::uint8_t connection_initial_=0;
    Reconnect reconnect_callback_=nullptr;
    void* reconnect_user_=nullptr;
    static void toast(void*,const char16_t*,const std::uint64_t*,std::uint32_t);
    static void message(void*,std::uint8_t,const char16_t*);
    static bool read(void*,const char*,void*,std::uint32_t,bool);
    static std::uintptr_t launch_connect(void*,std::uint8_t);
    static std::uintptr_t launch(void*,ThreadKind,Reconnect,void*);
    static DWORD WINAPI connect_entry(void*);
    static DWORD WINAPI movement_entry(void*);
    static DWORD WINAPI reconnect_entry(void*);
    static std::uintptr_t create_thread(LPTHREAD_START_ROUTINE,void*);
};
}
