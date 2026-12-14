#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#include "../render_options/render_options.hpp"
namespace neptune::render_window {
struct Window {HWND handle;HINSTANCE instance;WNDPROC procedure;};
struct System {
    decltype(&DestroyWindow) destroy;
    decltype(&PeekMessageA) peek;
    decltype(&TranslateMessage) translate;
    decltype(&DispatchMessageA) dispatch;
    decltype(&LoadIconA) load_icon;
    decltype(&RegisterClassExA) register_class;
    decltype(&GetLastError) last_error;
    decltype(&CreateWindowExA) create;
    decltype(&SetLayeredWindowAttributes) layered;
    decltype(&DwmExtendFrameIntoClientArea) extend;
};
struct Failure {void* user;void(*fail)(void*,std::uint8_t,std::uint32_t);};
System windows_system() noexcept;
// A485D..A48B4. The original rebuild drain also removes WM_QUIT; it is not
// the same as render_tail's recovery drain, which reposts that message.
void close(Window&,const System&,const Failure&);
// A48BE..A4942, retaining ERROR_CLASS_ALREADY_EXISTS handling and icon #101.
void register_class(const Window&,const System&,const Failure&);
// A4DD6..A5035. Startup retains the pre-device window, not account controls.
// Creates the actual WS_VISIBLE|WS_POPUP window; caller owns subsequent D3D,
// font, resource and menu initialization. Failure callback must not return.
// The original eleven-unit resolution buffers require formatted text to fit.
void create(Window&,const RECT&,render_options::State&,const System&,const Failure&,bool startup=false);
}
