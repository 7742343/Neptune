#include "render_tail.hpp"
#include "labels.hpp"
#include <immintrin.h>
#include <cstring>
namespace neptune::render_tail {
namespace {
WindowsContext& context(void* p){return *static_cast<WindowsContext*>(p);}
void rectangle(void* p,RECT& out){GetClientRect(context(p).window,&out);}
bool iconic(void* p){return IsIconic(context(p).window)!=0;}
std::int32_t present(void* p,std::uint32_t sync,std::uint32_t flags){return context(p).swap_chain->Present(sync,flags);}
void idle(void*,bool active){if(active)_mm_pause();else SwitchToThread();}
std::int64_t ticks(void* p){LARGE_INTEGER counter;QueryPerformanceCounter(&counter);const auto bits=static_cast<std::uint64_t>(counter.QuadPart)*10000u;std::int64_t signed_value;std::memcpy(&signed_value,&bits,8);return signed_value/context(p).clock_divisor;}
std::int32_t reason(void* p){auto* d=context(p).device;return d?d->GetDeviceRemovedReason():0;}
bool ready(void* p){return available(context(p).used_warp,D3D11CreateDevice);}
void wait(void*,std::uint32_t ms,std::uint32_t mask,std::uint32_t flags){MsgWaitForMultipleObjectsEx(0,nullptr,ms,mask,flags);}
bool peek(void*,MSG& message){return PeekMessageA(&message,nullptr,0,0,PM_REMOVE)!=0;}
void translate(void*,const MSG& message){TranslateMessage(&message);}
void dispatch(void*,const MSG& message){DispatchMessageA(&message);}
void quit(void*,std::int32_t code){PostQuitMessage(code);}
void notify(void* p,std::int32_t status,std::int32_t removed){auto& c=context(p);const std::uint64_t values[]{static_cast<std::uint32_t>(status),static_cast<std::uint32_t>(removed)};c.notification(c.notification_user,device_lost_labels[c.language],values);}
}
System windows_system(WindowsContext& c)noexcept{return {&c,rectangle,iconic,present,idle,ticks};}
RecoverySystem windows_recovery(WindowsContext& c)noexcept{return {&c,reason,ready,wait,peek,translate,dispatch,quit,notify};}
}
