// EB2 component test. It neither starts Neptune nor uses a game/DMA backend.
#include "display_runtime.hpp"
#include <cstdlib>
#include <iostream>
#include <map>
#include <stdexcept>
namespace D=neptune::display;
namespace {
unsigned checks=0;
void check(bool result,const char* message){++checks;if(!result)throw std::runtime_error(message);}
struct Heap {
    std::map<void*,std::size_t> live;
    static void* allocate(void* p,std::size_t n){auto& self=*static_cast<Heap*>(p);auto* data=std::malloc(n?n:1);if(!data)throw std::bad_alloc();self.live[data]=n;return data;}
    static void release(void* p,void* data){auto& self=*static_cast<Heap*>(p);check(self.live.erase(data)==1,"Unexpected release");std::free(data);}
    static void fail(void*,const char* reason){throw std::runtime_error(reason);}
    ~Heap(){for(auto x:live)std::free(x.first);}
};
DWORD WINAPI producer(void* p){auto& state=*static_cast<D::Producer*>(p);while(state.enabled.load(std::memory_order_acquire))Sleep(1);return 0;}
}
int main(){try{
    Heap heap;neptune::font::RasterMemory memory{&heap,Heap::allocate,Heap::release,Heap::fail};D::State state{};
    const auto api=D::windows_system();check(D::enumerate(state,api,memory)==0,"Real monitor enumeration");check(state.count>0 && state.count<=4,"Monitor count");
    for(int i=0;i<state.count;++i){check(state.monitors[i].name && state.monitors[i].name[0],"Actual monitor name");if(i)check(D::compare(state.monitors[i-1],state.monitors[i])<=0,"Monitor ordering");}
    const auto count=state.count;const auto maximum_frequency=state.maximum_frequency;
    check(D::enumerate(state,api,memory)==0,"Repeated monitor enumeration");check(state.count==count,"Repeated count");
    for(const auto& m:state.monitors)if(m.name)Heap::release(&heap,m.name);check(heap.live.empty(),"Temporary arrays and owned names released");
    for(unsigned extra=0;extra<2;++extra){
        D::Producer state{};state.enabled=1;state.has_extra=static_cast<std::uint8_t>(extra);state.extra=extra?CreateEventW(nullptr,TRUE,FALSE,nullptr):nullptr;if(extra)check(state.extra!=nullptr,"Create owned event");
        state.thread=CreateThread(nullptr,0,producer,&state,0,nullptr);check(state.thread!=nullptr,"Create owned producer");const auto thread=state.thread,event=state.extra;
        D::stop(state,D::windows_threads());check(state.enabled.load()==0,"Original stop flag");DWORD flags=0;check(!GetHandleInformation(thread,&flags) && GetLastError()==ERROR_INVALID_HANDLE,"Original thread close");
        if(extra)check(!GetHandleInformation(event,&flags) && GetLastError()==ERROR_INVALID_HANDLE,"Original optional handle close");check(state.thread==thread && state.extra==event,"Original handle fields retained");
    }
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"monitors\":"<<count<<",\"maximum_frequency\":"<<maximum_frequency<<",\"real_win32\":true,\"producer_cycles\":2,\"whole_application\":false}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
