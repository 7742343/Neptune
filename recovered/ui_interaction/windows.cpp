#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "ui_interaction.hpp"
#include <windows.h>
namespace neptune::ui::interaction {
namespace {
std::int16_t async_state(void*,std::int32_t key){return GetAsyncKeyState(key);}
void minimize(void* hwnd){SendMessageA(static_cast<HWND>(hwnd),0x112,0xf020,0);}
void move_window(void* hwnd,std::int32_t x,std::int32_t y){SetWindowPos(static_cast<HWND>(hwnd),nullptr,x,y,0,0,5);}
void paste(void*,char16_t* out,std::uint64_t capacity){
    if(!capacity)return;
    *out=0;
    if(capacity<=1||!OpenClipboard(nullptr))return;
    const auto handle=GetClipboardData(CF_UNICODETEXT);
    if(handle){
        const auto* text=static_cast<const char16_t*>(GlobalLock(handle));
        if(text){
            std::uint64_t used=0;
            while(*text&&used<capacity-1){if(static_cast<std::uint16_t>(*text-0x21u)<0x5eu)out[used++]=*text;++text;}
            out[used]=0;GlobalUnlock(handle);
        }
    }
    CloseClipboard();
}
}
Keys windows_keys(){Keys out{};out.async_state=async_state;return out;}
Platform windows_platform(void* hwnd){return {hwnd,minimize,move_window,paste};}
}
