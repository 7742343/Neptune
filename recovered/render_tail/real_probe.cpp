#include "render_tail.hpp"
#include "labels.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>
namespace T=neptune::render_tail;
namespace {
unsigned checks=0,notices=0,language=0;
void check(bool value,const char* why){++checks;if(!value)throw std::runtime_error(why);}
template<class V>struct Com{V* p=nullptr;~Com(){if(p)p->Release();}};
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM p,LPARAM q){return DefWindowProcA(w,m,p,q);}
void notice(void*,const char16_t* format,const std::uint64_t* args){check(format==T::device_lost_labels[language],"Original language notification");check(args[0]==0x887a0005u&&args[1]==0,"Loss input and real healthy WARP reason");++notices;}
}
int main(){try{
 char host[256]{};DWORD n=sizeof(host);check(GetComputerNameA(host,&n)&&std::strcmp(host,"PC-20260922EB2")==0,"Verified EB2 only");
 WNDCLASSEXA cls{};cls.cbSize=sizeof(cls);cls.lpfnWndProc=proc;cls.hInstance=GetModuleHandleA(nullptr);cls.lpszClassName="NeptuneRenderTailOwnedProbe";check(RegisterClassExA(&cls)!=0,"Register owned class");
 HWND window=CreateWindowExA(0,cls.lpszClassName,"Neptune render-tail private test",WS_POPUP,0,0,640,480,nullptr,nullptr,cls.hInstance,nullptr);check(window!=nullptr,"Create hidden owned window");
 Com<ID3D11Device> device;Com<ID3D11DeviceContext> immediate;Com<IDXGISwapChain> swap;
 DXGI_SWAP_CHAIN_DESC desc{};desc.BufferDesc.Width=640;desc.BufferDesc.Height=480;desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.BufferCount=2;desc.OutputWindow=window;desc.Windowed=TRUE;desc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
 check(SUCCEEDED(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,7,&desc,&swap.p,&device.p,nullptr,&immediate.p)),"Real WARP swap chain");
 LARGE_INTEGER frequency;check(QueryPerformanceFrequency(&frequency)&&frequency.QuadPart>=1000,"Performance frequency");
 T::WindowsContext context{window,swap.p,device.p,1,frequency.QuadPart/1000,nullptr,notice,0};const auto api=T::windows_system(context);T::State state;state.maximum_frequency=60;state.timing_enabled=1;
 std::int64_t waited=0;
 for(unsigned i=0;i<16;++i){state.fps_limit=i&1?2000:180;state.fast_flag=(i>>1)&1;state.active=(i>>2)&1;state.completed=api.ticks(api.user);state.last_paced=state.completed;const auto result=T::present_and_pace(state,api);check(result.presented&&!result.device_lost&&result.status>=0,"Real Present");check(state.last_paced>state.completed,"Real QPC pacing advanced");waited+=state.last_paced-state.completed;}
 check(SetWindowPos(window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE)!=0,"Zero-size owned window");state.timing_enabled=0;check(!T::present_and_pace(state,api).presented,"Zero-area skips Present");
 check(SetWindowPos(window,nullptr,0,0,640,480,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE)!=0,"Restore owned client size");ShowWindow(window,SW_MINIMIZE);check(IsIconic(window)!=0,"Own window minimized");check(!T::present_and_pace(state,api).presented,"Minimized skips Present");ShowWindow(window,SW_HIDE);
 for(language=0;language<13;++language){context.language=language;T::recover(static_cast<std::int32_t>(0x887a0005u),T::windows_recovery(context));}
 check(notices==13,"Real recovery adapter delivered all 13 notifications");const auto hardware_available=T::available(0,D3D11CreateDevice);
 immediate.p->ClearState();check(DestroyWindow(window)!=0,"Destroy own window");check(UnregisterClassA(cls.lpszClassName,cls.hInstance)!=0,"Unregister own class");
 std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"real_present_frames\":16,\"paced_ticks\":"<<waited<<",\"notification_languages\":"<<notices<<",\"real_hardware_readiness_result\":"<<(hardware_available?"true":"false")<<",\"driver\":\"D3D11_WARP\",\"synthetic_recovery_input\":true,\"actual_device_loss_observed\":false,\"whole_application\":false}\n";return 0;
}catch(const std::exception& e){std::cerr<<"Failed after "<<checks<<" checks: "<<e.what()<<" Win32="<<GetLastError()<<'\n';return 1;}}
