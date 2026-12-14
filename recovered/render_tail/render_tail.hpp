#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <atomic>
#include <cstdint>
namespace neptune::render_tail {
struct State {
    std::int16_t fps_limit=0;
    std::uint32_t maximum_frequency=0;
    std::uint8_t timing_enabled=0,fast_flag=0;
    std::atomic<std::uint8_t> active{0}; // Original 2E8203, reread while waiting.
    std::int64_t completed=0,last_paced=0;
};
struct System {
    void* user;
    void(*client_rectangle)(void*,RECT&);
    bool(*iconic)(void*);
    std::int32_t(*present)(void*,std::uint32_t,std::uint32_t);
    void(*idle)(void*,bool active); // PAUSE when active, SwitchToThread otherwise.
    std::int64_t(*ticks)(void*);    // Original B270C, 100-ns units.
};
struct Result {bool presented=false,device_lost=false;std::int32_t status=0;};
// A6398..A64E1, after the caller's original frame::end. A zero rate on the
// entered pacing path is an original division fault, not a successful fallback.
Result present_and_pace(State&,const System&);
struct RecoverySystem {
    void* user;
    std::int32_t(*removed_reason)(void*);
    bool(*available)(void*);
    void(*wait_messages)(void*,std::uint32_t,std::uint32_t,std::uint32_t);
    bool(*peek)(void*,MSG&);
    void(*translate)(void*,const MSG&);
    void(*dispatch)(void*,const MSG&);
    void(*post_quit)(void*,std::int32_t);
    void(*notify)(void*,std::int32_t present_status,std::int32_t removed_reason);
};
// A6544..A6640 local-software path: up to 30 real availability checks,
// message dispatch, WM_QUIT repost, then the original notification.
// The caller must subsequently run the original resource rebuild.
void recover(std::int32_t present_status,const RecoverySystem&);
struct WindowsContext {
    HWND window;
    IDXGISwapChain* swap_chain;
    ID3D11Device* device;
    std::uint8_t used_warp;
    std::int64_t clock_divisor;
    void* notification_user;
    void(*notification)(void*,const char16_t*,const std::uint64_t*);
    std::uint32_t language;
};
System windows_system(WindowsContext&) noexcept;
RecoverySystem windows_recovery(WindowsContext&) noexcept;
// Original 81D1C, including Release of a returned device on failure.
bool available(std::uint8_t used_warp,decltype(&D3D11CreateDevice));
}
