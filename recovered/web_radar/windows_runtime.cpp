#include "web_radar.hpp"
#include <cstdlib>
#include <exception>
namespace neptune::web_radar {
namespace {
std::uintptr_t event(void*){return reinterpret_cast<std::uintptr_t>(CreateEventA(nullptr,FALSE,FALSE,nullptr));}
void close(void*,std::uintptr_t h){CloseHandle(reinterpret_cast<HANDLE>(h));}
void wait(void*,std::uintptr_t h){WaitForSingleObject(reinterpret_cast<HANDLE>(h),INFINITE);}
void signal(void*,std::uintptr_t h){SetEvent(reinterpret_cast<HANDLE>(h));}
void sleep(void*,std::uint32_t ms){Sleep(ms);}
void* allocate(void*,std::size_t size){auto* p=std::malloc(size);if(!p)std::terminate();return p;}
void* reallocate(void*,void* p,std::size_t size){p=std::realloc(p,size);if(!p)std::terminate();return p;}
void release(void*,void* p){std::free(p);}
std::uint32_t error(void*){return GetLastError();}
}
Runtime::Runtime(State& state,ActiveSource active,void* user,
    bool(*write)(void*,const char*,const void*,std::uint32_t))
    :state_(state),game_active_(active),setting_user_(user),write_(write),
     api_{this,event,launch,close,wait,signal,store,sleep,allocate,reallocate,release,error,
        {WinHttpOpen,WinHttpSetTimeouts,WinHttpConnect,WinHttpOpenRequest,WinHttpSendRequest,
        WinHttpReceiveResponse,WinHttpQueryHeaders,WinHttpQueryDataAvailable,WinHttpReadData,WinHttpCloseHandle}}{}
void Runtime::initialize(){web_radar::initialize(state_,api_);}
void Runtime::toggle(){request_toggle(state_,api_);}
void Runtime::auto_connect(){api_.close(api_.user,launch(this,Worker::saved));}
void* Runtime::resize_frame_buffer(void* data,std::size_t size){return api_.reallocate(api_.user,data,size);}
DWORD WINAPI Runtime::control_entry(void* p){auto& r=*static_cast<Runtime*>(p);control_worker(r.state_,r.api_);return 0;}
DWORD WINAPI Runtime::http_entry(void* p){auto& r=*static_cast<Runtime*>(p);http_worker(r.state_,r.game_active_,r.api_);return 0;}
DWORD WINAPI Runtime::saved_entry(void* p){auto& r=*static_cast<Runtime*>(p);saved_worker(r.state_,r.api_);return 0;}
std::uintptr_t Runtime::launch(void* p,Worker mode){
    const auto entry=mode==Worker::http?http_entry:mode==Worker::control?control_entry:saved_entry;
    return reinterpret_cast<std::uintptr_t>(CreateThread(nullptr,0,entry,p,0,nullptr));
}
bool Runtime::store(void* p,const char* key,const void* data,std::uint32_t size){auto& r=*static_cast<Runtime*>(p);return r.write_(r.setting_user_,key,data,size);}
}
