#include "notifications_win32.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace neptune::notifications {
namespace {
char16_t* allocate(void* p,std::size_t n) {
    auto& a=*static_cast<config::FileApi*>(p);
    return reinterpret_cast<char16_t*>(a.allocate(a.context,n));
}
void release(void* p,char16_t* data) {
    auto& a=*static_cast<config::FileApi*>(p);a.release(a.context,reinterpret_cast<std::uint8_t*>(data));
}
void sleep(void*,std::uint32_t milliseconds){Sleep(milliseconds);}
}
MemoryApi make_win32_memory(config::FileApi& api){return {&api,allocate,release,sleep};}
}
