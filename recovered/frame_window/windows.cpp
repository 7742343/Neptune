#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "frame_window.hpp"
#include <windows.h>
namespace neptune::frame {
namespace {
std::int64_t counter(void*){LARGE_INTEGER value;QueryPerformanceCounter(&value);return value.QuadPart;}
void quit(void*,std::int32_t code){PostQuitMessage(code);}
void cursor(void*,std::uintptr_t value){SetCursor(reinterpret_cast<HCURSOR>(value));}
std::intptr_t default_proc(void*,std::uintptr_t window,std::uint32_t message,std::uintptr_t wp,std::intptr_t lp){return DefWindowProcA(reinterpret_cast<HWND>(window),message,wp,lp);}
}
CounterApi windows_counter() noexcept {return {nullptr,counter};}
WindowApi windows_messages() noexcept {return {nullptr,quit,cursor,default_proc};}
}
