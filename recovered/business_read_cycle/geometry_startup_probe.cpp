// EB2-only oracle comparison. Real unchanged Embree allocation/scene calls;
// explicit scatter/thread/property inputs. No original worker is executed.
#include "geometry_startup.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace M=neptune::memory;
namespace E=neptune::embree_runtime;
namespace {
using Event=std::array<std::uint64_t,5>;
struct Case {
    const std::uint64_t* input;G::StartupApi native{};
    std::vector<Event> events;std::map<void*,std::size_t> live;
    void* device=nullptr;std::array<void*,2> scenes{};
    unsigned scene_count=0,scatter_count=0,thread_count=0;
};
thread_local Case* current=nullptr;
void check(bool ok){if(!ok)throw std::runtime_error("startup probe contract");}
void event(std::uint64_t op,std::uint64_t a=0,std::uint64_t b=0,std::uint64_t c=0,std::uint64_t result=0){current->events.push_back({op,a,b,c,result});}
std::uint64_t handle(void* p){if(!p)return 0;if(p==current->device)return 1;for(unsigned i=0;i<current->scene_count;++i)if(p==current->scenes[i])return i+2;throw std::runtime_error("unowned Embree handle");}
void* allocate(void*,std::size_t n){auto* p=HeapAlloc(GetProcessHeap(),0,n);check(p!=nullptr);current->live[p]=n;return p;}
void release(void*,void* p){check(current->live.erase(p)==1);check(HeapFree(GetProcessHeap(),0,p));}
void* device(const char* config){check(config==nullptr);current->device=current->native.new_device(config);check(current->device);event(1,0,0,0,1);return current->device;}
std::intptr_t property(void* p,std::uint32_t name){
    check(name>=0x20&&name<=0x22);auto result=current->native.property(p,name);
    const auto input=current->input[4+0x22-name];if(input!=~std::uint64_t{0})result=static_cast<std::intptr_t>(input);
    event(2,handle(p),name,0,static_cast<std::uint64_t>(result));return result;
}
void error_function(void* p,void(*callback)(void*,std::uint32_t,const char*),void* user){check(callback&&user==nullptr);event(3,handle(p),1,0);current->native.error_function(p,callback,user);}
void* scene(void* p){check(current->scene_count<2);auto* result=current->native.new_scene(p);check(result);current->scenes[current->scene_count++]=result;event(4,handle(p),0,0,handle(result));return result;}
void quality(void* p,std::uint32_t n){event(5,handle(p),n);current->native.scene_quality(p,n);}
void flags(void* p,std::uint32_t n){event(6,handle(p),n);current->native.scene_flags(p,n);}
void commit(void* p){event(7,handle(p));current->native.commit_scene(p);}
M::Handle scatter(M::Handle h,std::uint32_t pid,std::uint32_t flags){check(current->scatter_count<2);const auto result=current->input[current->scatter_count++];event(8,h,pid,flags,result);return result;}
HANDLE WINAPI thread(LPSECURITY_ATTRIBUTES security,SIZE_T size,LPTHREAD_START_ROUTINE entry,LPVOID parameter,DWORD flags,LPDWORD id){
    check(current->thread_count<2&&security==nullptr&&size==0&&flags==0&&id&&entry==G::geometry_worker_thread&&parameter);
    const auto* context=static_cast<G::WorkerThreadContext*>(parameter);check(context->cycle.dynamic==(current->thread_count==1));
    const auto result=current->input[2+current->thread_count++];*id=0x42;
    event(9,context->cycle.dynamic,0,0,result);return reinterpret_cast<HANDLE>(result);
}
bool bounded(void*,const float*,neptune::draw::Point&){throw std::runtime_error("startup must not project");}
bool unbounded(void*,const float*,neptune::draw::Point&){throw std::runtime_error("startup must not project");}
}
extern "C" __declspec(dllexport) int geometry_startup_probe(const char* directory,const std::uint64_t* input,std::uint64_t* out){
    try{
        char host[256]{};DWORD size=sizeof host;check(GetComputerNameA(host,&size)&&std::string(host)=="PC-20260922EB2");
        if(!E::ready())check(E::load_checked(directory).ready);
        Case state{};state.input=input;current=&state;check(G::bind_geometry_startup(state.native));
        G::Lifecycle life{};G::ScenePair scenes{};G::Publication publication{};
        G::StartupState startup{};startup.root_offset=static_cast<std::int32_t>(input[7]);
        G::Memory memory{nullptr,allocate,release};G::MeshHeap payloads{memory,nullptr};
        for(auto& t:life.transfers)G::initialize_table(t,sizeof(G::TransferGroup),memory);
        M::Handle vmm=0x12340000;M::System reads{};reads.operations[0].initialize=scatter;
        std::uint32_t pid=123,random=0;std::uint8_t valid=0,render=0,diagnostic=0;G::SourceRoots roots{};
        std::array<G::WorkerScratch,2> scratch{};std::array<G::Cache,2> cache{};std::array<G::SourceLists,2> lists{};
        std::array<G::SourceReader,2> readers{{{life.reads[0],reads,publication.option,pid},{life.reads[1],reads,publication.option,pid}}};
        G::WorkerCycleApi cycle_api{};
        std::array<G::WorkerCycleContext,2> cycles{{
            {scratch[0],cache[0],life.transfers[0],readers[0],roots,lists[0],0,false,publication,random,nullptr,nullptr,scenes.locks[0],memory,payloads,cycle_api},
            {scratch[1],cache[1],life.transfers[1],readers[1],roots,lists[1],0,true,publication,random,nullptr,nullptr,scenes.locks[1],memory,payloads,cycle_api}}};
        std::array<G::WorkerThreadContext,2> workers{{{cycles[0],life.stop_requested,valid,render,diagnostic},{cycles[1],life.stop_requested,valid,render,diagnostic}}};
        G::StartupApi api{device,property,error_function,scene,quality,flags,commit,thread};
        G::StartupContext context{startup,life,scenes,vmm,reads,memory,api,{&workers[0],&workers[1]}};
        const auto result=G::initialize_geometry(context,static_cast<std::int32_t>(input[8]),&state,bounded,unbounded);
        std::fill(out,out+512,0);out[0]=result;out[1]=static_cast<std::uint32_t>(startup.root_offset);out[2]=startup.packet_width;out[3]=life.stop_requested;
        out[4]=reinterpret_cast<std::uintptr_t>(life.workers[0]);out[5]=reinterpret_cast<std::uintptr_t>(life.workers[1]);
        out[6]=life.reads[0].handle;out[7]=life.reads[1].handle;out[8]=life.transfers[0].size;out[9]=life.transfers[1].size;
        out[10]=startup.bounded==bounded&&startup.projection_user==&state;out[11]=startup.unbounded==unbounded;
        out[12]=state.thread_count?cycles[0].device==life.device&&cycles[1].device==life.device&&cycles[0].scene==scenes.scenes[0]&&cycles[1].scene==scenes.scenes[1]&&cycles[0].root_offset==startup.root_offset&&cycles[1].root_offset==startup.root_offset:1;
        out[13]=life.device!=nullptr;out[14]=scenes.scenes[0]!=nullptr;out[15]=scenes.scenes[1]!=nullptr;
        out[16]=state.events.size();out[18]=state.scatter_count;out[19]=state.thread_count;
        check(state.events.size()*5+32<=512);std::memcpy(out+32,state.events.data(),state.events.size()*sizeof(Event));
        // Test teardown, outside observed events. Explicit thread handles are
        // not OS handles and must never be passed to Wait/CloseHandle.
        const auto& e=E::exports();for(auto* s:scenes.scenes)e.get<E::Release>(E::Export::rtcReleaseScene)(s);
        e.get<E::Release>(E::Export::rtcReleaseDevice)(life.device);
        for(auto& t:life.transfers){G::reset_transfer_registry(t,memory);release(nullptr,t.buckets);release(nullptr,t.head);}
        out[17]=state.live.size();check(state.live.empty());current=nullptr;return 0;
    }catch(...){current=nullptr;return 1;}
}
