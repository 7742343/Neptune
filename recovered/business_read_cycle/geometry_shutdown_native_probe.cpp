// EB2-only native consumer. Real Win32/Embree, explicit scatter-close recorder.
#include "geometry_shutdown.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include <cstdlib>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace M=neptune::memory;
namespace E=neptune::embree_runtime;
namespace {
void check(bool ok){if(!ok)throw std::runtime_error("shutdown probe invariant");}
struct Fixture {
 G::Lifecycle life;G::ScenePair scenes;G::ShutdownApi native;
 std::array<HANDLE,2> handles;std::array<void*,2> scene_handles;
 std::uint8_t valid=0xa1,ready=0xb2;
 std::array<bool,2> scatter_alive{true,true},kernel_alive{true,true},scene_alive{true,true};
 bool device_alive=true;std::map<void*,std::size_t> live;
 std::vector<std::array<std::uint64_t,15>> observations;
 void observe(unsigned id){const auto& l=life;observations.push_back({id,bool(l.workers[0]),bool(l.workers[1]),
  static_cast<std::uint64_t>(l.stop_requested),bool(l.device),bool(scenes.scenes[0]),bool(scenes.scenes[1]),
  l.reads[0].handle,l.reads[0].kind,l.reads[0].requested_kind,l.reads[1].handle,l.reads[1].kind,
  l.reads[1].requested_kind,valid,ready});}
};
thread_local Fixture* f;
void* allocate(void*,std::size_t n){auto* p=HeapAlloc(GetProcessHeap(),0,n);check(p!=nullptr);f->live.emplace(p,n);return p;}
void release(void*,void* p){check(f->live.erase(p)==1);check(HeapFree(GetProcessHeap(),0,p));}
DWORD WINAPI wait(HANDLE h,DWORD timeout){auto i=h==f->handles[0]?0u:1u;check(h==f->handles[i]&&f->kernel_alive[i]&&timeout==INFINITE);f->observe(1+i);return f->native.wait(h,timeout);}
BOOL WINAPI close(HANDLE h){auto i=h==f->handles[0]?0u:1u;check(h==f->handles[i]&&f->kernel_alive[i]);f->observe(3+i);f->kernel_alive[i]=false;return f->native.close(h);}
void scene(void* h){auto i=h==f->scene_handles[0]?0u:1u;check(h==f->scene_handles[i]&&f->scene_alive[i]);f->observe(7+i);f->scene_alive[i]=false;f->native.release_scene(h);}
void device(void* h){check(h==f->life.device&&f->device_alive);f->observe(9);f->device_alive=false;f->native.release_device(h);}
template<unsigned Kind>void scatter(M::Handle h){const auto i=static_cast<unsigned>((h-0x3100)/0x100);check(i<2&&h==0x3100+i*0x100&&f->scatter_alive[i]);check((f->life.reads[i].kind!=0)==Kind);f->observe(5+i);f->scatter_alive[i]=false;}
}
int main(int argc,char** argv){try{
 check(argc==4);char computer[256]{};DWORD n=sizeof computer;
 check(GetComputerNameA(computer,&n)&&std::string(computer)=="PC-20260922EB2");
 Fixture test;f=&test;check(!G::bind_shutdown(f->native));
 check(E::load_checked(argv[1]).ready&&G::bind_shutdown(f->native));
 const auto& exports=E::exports();f->life.device=exports.get<E::NewDevice>(E::Export::rtcNewDevice)(nullptr);check(f->life.device);
 const auto new_scene=exports.get<E::NewScene>(E::Export::rtcNewScene);
 const G::Memory memory{nullptr,allocate,release};
 for(unsigned i=0;i<2;++i){
  f->handles[i]=f->life.workers[i]=CreateEventW(nullptr,FALSE,TRUE,nullptr);check(f->handles[i]);
  f->scene_handles[i]=f->scenes.scenes[i]=new_scene(f->life.device);check(f->scene_handles[i]);
  f->life.reads[i]={0x3100+i*0x100,static_cast<std::uint32_t>(std::stoul(argv[2+i])),7+i};
  G::initialize_table(f->life.transfers[i],sizeof(G::TransferGroup),memory);
 }
 M::System reads{};reads.operations[0].close=scatter<0>;reads.operations[1].close=scatter<1>;
 G::shutdown(f->life,f->scenes,f->valid,f->ready,reads,memory,{wait,close,scene,device});f->observe(10);
 for(unsigned i=0;i<2;++i){check(!f->scatter_alive[i]&&!f->kernel_alive[i]&&!f->scene_alive[i]);auto& t=f->life.transfers[i];check(t.size==0&&t.count==8&&t.head->next==t.head);release(nullptr,t.buckets);release(nullptr,t.head);}
 check(!f->device_alive&&f->live.empty());
 std::cout<<"{\"pass\":true,\"observations\":[";
 for(std::size_t i=0;i<f->observations.size();++i){if(i)std::cout<<',';std::cout<<'[';for(unsigned j=0;j<15;++j){if(j)std::cout<<',';std::cout<<f->observations[i][j];}std::cout<<']';}
 std::cout<<"],\"scope\":\"actual shutdown C++ with native OS/Embree; test scatter-close recorder; not original workers or DMA\"}\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
