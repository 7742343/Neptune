#define NOMINMAX
#include "frame_window.hpp"
#include <windows.h>
#include <iostream>
#include <stdexcept>
namespace F=neptune::frame;
namespace {F::WindowState state{};unsigned checks=0;void check(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){return F::window_message(state,F::windows_messages(),reinterpret_cast<std::uintptr_t>(hwnd),msg,wp,lp);}}
int main(){try{
    const auto clock=F::windows_counter();LARGE_INTEGER before,after;QueryPerformanceCounter(&before);const auto value=clock.query(clock.user);QueryPerformanceCounter(&after);check(value>=before.QuadPart && value<=after.QuadPart,"Real QPC boundaries");
    WNDCLASSEXA cls{};cls.cbSize=sizeof(cls);cls.lpfnWndProc=proc;cls.hInstance=GetModuleHandleA(nullptr);cls.lpszClassName="NeptuneRecoveredWindowProbe";check(RegisterClassExA(&cls)!=0,"Register isolated class");
    const auto hwnd=CreateWindowExA(0,cls.lpszClassName,"Neptune component probe",WS_OVERLAPPED,0,0,32,32,nullptr,nullptr,cls.hInstance,nullptr);check(hwnd!=nullptr,"Create hidden test window");
    check(SendMessageA(hwnd,WM_SETCURSOR,0,MAKELPARAM(HTCLIENT,WM_MOUSEMOVE))==1,"Original cursor consumer");
    SendMessageA(hwnd,WM_DISPLAYCHANGE,32,MAKELPARAM(800,600));check(state.display_changed==1,"Display-change flag");
    SendMessageA(hwnd,WM_CLOSE,0,0);check(state.exit_requested==1,"Close request flag");check(IsWindow(hwnd)!=0,"Close does not destroy original window early");
    check(DestroyWindow(hwnd)!=0,"Normal destroy");MSG msg{};check(PeekMessageA(&msg,nullptr,WM_QUIT,WM_QUIT,PM_REMOVE)!=0,"Original destroy posts thread quit");check(msg.wParam==0,"Quit code zero");check(UnregisterClassA(cls.lpszClassName,cls.hInstance)!=0,"Unregister isolated class");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"real_qpc\":true,\"real_win32_messages\":true,\"hidden_window\":true,\"whole_application\":false}\n";return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
