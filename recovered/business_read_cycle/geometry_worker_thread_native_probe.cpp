// EB2-only: actual original Embree, real OS threads/waits/sleeps and stop word.
#include "geometry_worker_thread.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include <xmmintrin.h>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace M=neptune::memory;
namespace E=neptune::embree_runtime;
namespace {
std::uint32_t checks=0;
void check(bool value,const char* message){++checks;if(!value)throw std::runtime_error(message);}
struct Fixture {
    std::map<void*,std::size_t> live;
    G::Publication publication{};volatile LONG64 stop=0;
    std::vector<std::uint32_t> sleeps;std::uint32_t commits=0,ticks=0;
    void(*native_commit)(void*)=nullptr;G::WorkerThreadContext* context=nullptr;
    bool begin_disabled=false;std::string error;
};
thread_local Fixture* f=nullptr;
void* allocate(void*,std::size_t n){auto* p=HeapAlloc(GetProcessHeap(),0,n);check(p!=nullptr,"HeapAlloc");f->live[p]=n;return p;}
void release(void*,void* p){check(f->live.erase(p)==1,"owned free");check(HeapFree(GetProcessHeap(),0,p),"HeapFree");}
void* resize(void*,void* p,std::size_t n){check(f->live.erase(p)==1,"owned realloc");auto* q=HeapReAlloc(GetProcessHeap(),0,p,n);check(q!=nullptr,"HeapReAlloc");f->live[q]=n;return q;}
void WINAPI sleep(DWORD ms){
    f->sleeps.push_back(ms);Sleep(ms);
    if(f->begin_disabled&&f->sleeps.size()==1)f->publication.enabled=1;
}
ULONGLONG WINAPI tick(){
    ++f->ticks;check(GetThreadPriority(GetCurrentThread())==THREAD_PRIORITY_NORMAL,"priority");
    check((_mm_getcsr()&0x8040u)==0x8040u,"FTZ DAZ");return GetTickCount64();
}
void commit(void* scene){f->native_commit(scene);++f->commits;InterlockedExchange64(&f->stop,1);}
DWORD WINAPI entry(void* ptr){f=static_cast<Fixture*>(ptr);try{return G::geometry_worker_thread(f->context);}catch(const std::exception& e){f->error=e.what();return 77;}}
void run(bool dynamic,bool disabled){
    Fixture fixture;f=&fixture;f->begin_disabled=disabled;auto& pub=f->publication;
    pub.enabled=!disabled;pub.ready=pub.allow_static=pub.allow_dynamic=1;pub.world=0x1234567800ull;pub.distance_squared=100000000.f;
    G::Memory memory{nullptr,allocate,release};G::MeshHeap payloads{memory,resize};
    G::Cache cache{};G::Table transfers{};G::WorkerScratch scratch{};G::WorkerCycleApi api{};
    for(auto [table,n]:{std::pair{&cache.bindings,sizeof(G::Binding)},std::pair{&cache.bodies,sizeof(G::Body)},std::pair{&cache.shapes,sizeof(G::Shape)},std::pair{&cache.meshes,sizeof(G::Mesh)},std::pair{&transfers,sizeof(G::TransferGroup)}})G::initialize_table(*table,n,memory);
    check(G::bind_geometry_worker_cycle(api),"cycle binding");f->native_commit=api.publish.commit_scene;api.publish.commit_scene=commit;
    const auto& e=E::exports();auto* device=e.get<E::NewDevice>(E::Export::rtcNewDevice)(nullptr);check(device!=nullptr,"device");auto* scene=api.mesh.build.new_scene(device);check(scene!=nullptr,"scene");
    api.mesh.build.scene_flags(scene,1);api.mesh.build.scene_quality(scene,0);api.mesh.build.commit_scene(scene);
    SRWLOCK lock{};M::Scatter scatter{};M::System system{};std::uint32_t pid=0,random=0;
    G::SourceReader reader{scatter,system,pub.option,pid};G::SourceRoots roots{};G::SourceLists lists{};
    G::WorkerCycleContext cycle{scratch,cache,transfers,reader,roots,lists,0x2450,dynamic,pub,random,device,scene,lock,memory,payloads,api};
    const volatile std::uint8_t valid=1,render_model=0,diagnostic=1;
    G::WorkerThreadContext context{cycle,f->stop,valid,render_model,diagnostic};context.os.sleep=sleep;context.os.tick=tick;f->context=&context;
    DWORD id=0;const auto thread=CreateThread(nullptr,0,entry,f,0,&id);check(thread!=nullptr&&id!=GetCurrentThreadId(),"real worker thread");
    check(WaitForSingleObject(thread,30000)==WAIT_OBJECT_0,"worker timeout");DWORD exit=0;check(GetExitCodeThread(thread,&exit)&&exit==0&&f->error.empty(),"worker exit");check(CloseHandle(thread),"close thread");
    check(f->commits==1&&f->ticks==2&&f->stop==1,"one complete cycle and stop");
    std::vector<std::uint32_t> expected{1000,dynamic?200u:1000u};if(disabled)expected.insert(expected.begin(),1000);check(f->sleeps==expected,"original idle/world-switch/active cadence");
    check(e.get<E::DeviceError>(E::Export::rtcGetDeviceError)(device)==0,"Embree consumer error");check(f->live.size()==10,"scratch ownership returned");
    for(auto* table:{&cache.bindings,&cache.bodies,&cache.shapes,&cache.meshes,&transfers}){check(table->size==0,"empty final cache");release(nullptr,table->buckets);release(nullptr,table->head);}check(f->live.empty(),"no leaked allocations");
    api.cleanup.release_scene(scene);e.get<E::Release>(E::Export::rtcReleaseDevice)(device);
}
}
int main(int argc,char** argv){try{
    char name[256]{};DWORD n=sizeof name;check(GetComputerNameA(name,&n)&&std::string(name)=="PC-20260922EB2","EB2 only");check(argc==2&&E::load_checked(argv[1]).ready,"runtime directory");
    for(bool dynamic:{false,true})for(bool disabled:{false,true})run(dynamic,disabled);
    std::cout<<"{\"status\":\"PASS\",\"cases\":4,\"real_threads\":4,\"checks\":"<<checks<<",\"scope\":\"original loop scheduling semantics;real threads,Sleep,GetTickCount64,SRW and original Embree;empty source roots;not DMA or full application\"}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
