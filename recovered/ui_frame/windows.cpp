#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "ui_frame.hpp"
#include <windows.h>
namespace neptune::ui::frame {
namespace {
bool iconic(void* h){return IsIconic(static_cast<HWND>(h))!=0;}
void sleep(void*,std::uint32_t ms){Sleep(ms);}
bool cursor(void*,PointI* p){static_assert(sizeof(PointI)==sizeof(POINT));return GetCursorPos(reinterpret_cast<POINT*>(p))!=0;}
bool foreground(void* h){return GetForegroundWindow()==static_cast<HWND>(h);}
}
System windows_system(void* hwnd){return {hwnd,iconic,sleep,cursor,foreground};}
}
