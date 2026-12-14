#pragma once
#include <winsock2.h>
#include <windows.h>
#include <array>
#include <atomic>
#include <cstdint>

namespace neptune::devices {
struct Step { std::int8_t x, y; };
struct Path { std::array<Step,512> steps{}; std::uint32_t count=0; };
Path movement_path(); // Original 892C trajectory, including closing steps.

using Check = std::int32_t(*)(void*,std::uint8_t);
using Move = std::int32_t(*)(void*,std::uint16_t,std::uint16_t);
using ByteOperation = std::int32_t(*)(void*,std::uint8_t);
using WordOperation = std::int32_t(*)(void*,std::uint16_t);
using Reconnect = std::int32_t(*)(void*);
struct Driver {
    void* user=nullptr;
    Check check=nullptr;                     // 28DCB8
    Move move=nullptr;                       // 28DCC0
    ByteOperation operation_c8=nullptr;      // 28DCC8; semantics not named yet
    ByteOperation operation_d0=nullptr;      // 28DCD0
    ByteOperation right_button=nullptr;      // 28DCD8; C268/BAA4/C49C/C4D0 take a byte
    WordOperation operation_e0=nullptr;      // 28DCE0
    Reconnect reconnect=nullptr;             // 28DCE8
};
// Original disconnected dispatch (B1D8): check returns 1, others return 0.
// These are not a simulated connected device or an implementation of a device.
void reset_dispatch(Driver&);
bool is_reset_dispatch(const Driver&);

struct Status {
    std::uint8_t connected=0, testing=0;
    std::uint16_t value=0x700; // low byte: device type; high byte: status
    std::uint32_t buffer_index=0;
    char16_t buffers[13][2][64]{};
    std::array<std::atomic<const char16_t*>,13> displayed{};
};
// The valid original domain is type 0..26, status 0..7, buffer_index 0/1.
const char16_t* publish_status(Status&,std::uint16_t value,std::int32_t rate); // B5A8
struct Transport {
    SOCKET socket=INVALID_SOCKET;
    HANDLE serial=INVALID_HANDLE_VALUE;
    std::uint8_t pending=0;
    OVERLAPPED overlapped{};
};
struct Runtime {
    Status status;
    Driver driver;
    Transport transport;
    std::atomic<std::uint64_t> testing_lock{0},reconnecting{0};
    std::uint32_t language=0;
    std::int64_t ticks_per_ms=10000;
    // Production binds original 28EFF4. Component callers may retain their
    // own value, but a device worker must not freeze the UI language at launch.
    const std::uint32_t* language_source=nullptr;
    std::uint32_t current_language() const noexcept {return language_source?*language_source:language;}
};
enum class ThreadKind { movement_test, reconnect };
// The application supplies its notification queue and thread adapter. Both are
// mandatory consumers, not optional no-op callbacks. Device APIs stay separate.
struct Environment {
    void* user;
    void(*toast)(void*,const char16_t*,const std::uint64_t*,std::uint32_t);
    std::uintptr_t(*launch)(void*,ThreadKind,Reconnect,void*);
    decltype(&::QueryPerformanceCounter) counter=&::QueryPerformanceCounter;
    decltype(&::Sleep) sleep=&::Sleep;
    decltype(&::CloseHandle) close_handle=&::CloseHandle;
    decltype(&::closesocket) close_socket=&::closesocket;
    decltype(&::CancelIoEx) cancel_io=&::CancelIoEx;
    decltype(&::GetOverlappedResult) overlapped_result=&::GetOverlappedResult;
};
void close_transport(Transport&,const Environment&); // AC04 then 9534
void disconnect(Runtime&,const Environment&); // B57C
std::int32_t reconnect_now(Runtime&,const Environment&); // B81C
std::uint32_t reconnect_worker(Runtime&,const Environment&,Reconnect,void*); // B8EC
std::int32_t check(Runtime&,const Environment&,std::uint8_t); // B718
std::int32_t operation_c8(Runtime&,const Environment&,std::uint8_t); // B748
std::int32_t operation_d0(Runtime&,const Environment&,std::uint8_t); // B778
std::int32_t move(Runtime&,const Environment&,std::uint16_t,std::uint16_t); // B7A8
std::int32_t operation_e0(Runtime&,const Environment&,std::uint16_t); // B7E8
void request_movement_test(Runtime&,const Environment&); // B69C
std::uint32_t movement_worker(Runtime&,const Environment&); // 892C
}
