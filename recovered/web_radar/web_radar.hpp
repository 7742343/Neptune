#pragma once
// Original local/LAN Web Radar client, not the authorization/coordinate relay.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace neptune::web_radar {
struct Saved {
    std::uint8_t enabled=0;                   // 2A73E0
    std::array<char,31> address{{'1','2','7','.','0','.','0','.','1'}};
    std::array<char,6> port{{'7','8','9','1'}};
};
static_assert(sizeof(Saved)==38);
struct Frame {
    alignas(8) volatile LONG64 gate=0;        // 2A7360 + index*40
    std::uint64_t generation=0;
    char* data=nullptr;
    std::uint64_t capacity=0;
    std::uint64_t size=0;
};
static_assert(sizeof(Frame)==40 && offsetof(Frame,data)==16);
struct State {
    volatile std::int8_t control=0;           // 2A5D0D: 1 starting,0 running,2 stop,-1 failed
    volatile std::uint8_t connected=0;        // 2A5D0F, also true while disconnecting
    std::int32_t status=0;                    // 2A7328
    std::uintptr_t event=0;                   // 2A7330, auto-reset
    std::array<Frame,3> frames;
    alignas(8) volatile LONG64 operation=0;   // 2A73D8, bit zero is the request gate
    Saved saved;
    std::array<char16_t,31> address{{u'1',u'2',u'7',u'.',u'0',u'.',u'0',u'.',u'1'}};
    std::array<char16_t,6> port{{u'7',u'8',u'9',u'1'}};
    std::array<const char16_t*,13> status_labels;
    std::array<const char16_t*,13> button_labels;
    State();
};
enum class Worker : std::uint32_t { control=0,http=1,saved=2 };
struct Http {
    decltype(&::WinHttpOpen) open;
    decltype(&::WinHttpSetTimeouts) timeouts;
    decltype(&::WinHttpConnect) connect;
    decltype(&::WinHttpOpenRequest) request;
    decltype(&::WinHttpSendRequest) send;
    decltype(&::WinHttpReceiveResponse) receive;
    decltype(&::WinHttpQueryHeaders) headers;
    decltype(&::WinHttpQueryDataAvailable) available;
    decltype(&::WinHttpReadData) read;
    decltype(&::WinHttpCloseHandle) close;
};
struct Api {
    void* user;
    std::uintptr_t(*create_event)(void*);
    std::uintptr_t(*launch)(void*,Worker);
    void(*close)(void*,std::uintptr_t);
    void(*wait)(void*,std::uintptr_t);
    void(*signal)(void*,std::uintptr_t);
    bool(*write_setting)(void*,const char*,const void*,std::uint32_t);
    void(*sleep)(void*,std::uint32_t);
    void*(*allocate)(void*,std::size_t);
    void*(*reallocate)(void*,void*,std::size_t);
    void(*release)(void*,void*);
    std::uint32_t(*error)(void*);
    Http http;
};
void publish_status(State&,std::int32_t);     // 733A8 + 49900/49924
void initialize(State&,const Api&);          // 7333C, does not clear Saved/inputs
void request_toggle(State&,const Api&);      // 77380
std::int32_t connect(State&,const Api&);      // 7329C, signed control result
void disconnect(State&,const Api&);          // 73308
void control_worker(State&,const Api&);      // 770F4
void saved_worker(State&,const Api&);        // C5FC
// Original 2E8203 is shared with render/producer pacing. Standalone differential
// probes can still supply a byte; the application uses its actual atomic owner.
// Never reinterpret an atomic object as an unrelated volatile byte reference.
class ActiveSource {
    const volatile std::uint8_t* byte_=nullptr;
    const std::atomic<std::uint8_t>* atomic_=nullptr;
public:
    ActiveSource(const volatile std::uint8_t& value) noexcept:byte_(&value){}
    ActiveSource(const std::atomic<std::uint8_t>& value) noexcept:atomic_(&value){}
    std::uint8_t load()const noexcept {
        return atomic_?atomic_->load(std::memory_order_seq_cst):*byte_;
    }
    bool aliases(const std::atomic<std::uint8_t>& value)const noexcept{return atomic_==&value;}
};
void http_worker(State&,ActiveSource game_active,const Api&); // 73430
void* menu_field(State&,std::uint32_t,std::size_t) noexcept;

// The same stable owner is used by render callbacks and both native threads.
// Keep it alive until process shutdown or every owned worker has returned.
class Runtime {
public:
    Runtime(State&,ActiveSource game_active,void* setting_user,
            bool(*write_setting)(void*,const char*,const void*,std::uint32_t));
    Runtime(const Runtime&)=delete;
    Runtime& operator=(const Runtime&)=delete;
    void initialize();
    void toggle();
    void auto_connect();
    // Main-frame producer grows the same buffers allocated by the HTTP owner.
    // Keep this allocator family paired; application/file HeapReAlloc is not it.
    void* resize_frame_buffer(void*,std::size_t);
    bool uses_active(const std::atomic<std::uint8_t>& value)const noexcept{return game_active_.aliases(value);}
private:
    State& state_;ActiveSource game_active_;
    void* setting_user_;bool(*write_)(void*,const char*,const void*,std::uint32_t);
    Api api_;
    static DWORD WINAPI control_entry(void*);
    static DWORD WINAPI http_entry(void*);
    static DWORD WINAPI saved_entry(void*);
    static std::uintptr_t launch(void*,Worker);
    static bool store(void*,const char*,const void*,std::uint32_t);
};
}
