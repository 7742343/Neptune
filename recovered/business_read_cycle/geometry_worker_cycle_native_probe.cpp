// EB2-only integration: explicit SourceReader API data, unchanged original
// Embree and native SRW locks. No target process, substitute DLL, or game model.
#include "geometry_worker_cycle.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include <xmmintrin.h>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace M=neptune::memory;
namespace E=neptune::embree_runtime;
namespace {
std::string phase;std::uint64_t checks=0,rays=0,cycles=0,reads=0;
void check(bool ok,const char* what){++checks;if(!ok)throw std::runtime_error(phase+": "+what);}
struct Request {std::uint64_t address;std::uint32_t size;void* output;std::uint32_t* received;};
struct Fixture {std::map<std::uint64_t,std::vector<std::uint8_t>> data;std::map<void*,std::size_t> live;std::vector<Request> requests;};
Fixture* fixture;
void* allocate(void*,std::size_t n){auto* p=HeapAlloc(GetProcessHeap(),0,n);check(p!=nullptr,"allocate");fixture->live[p]=n;return p;}
void release(void*,void* p){check(fixture->live.erase(p)==1,"owned free");check(HeapFree(GetProcessHeap(),0,p)!=0,"HeapFree");}
void* resize(void*,void* p,std::size_t n){check(fixture->live.erase(p)==1,"owned resize");auto* q=HeapReAlloc(GetProcessHeap(),0,p,n);check(q!=nullptr,"HeapReAlloc");fixture->live[q]=n;return q;}
std::int32_t prepare(M::Handle handle,std::uint64_t address,std::uint32_t size,void* output,std::uint32_t* received){
    check(handle==reinterpret_cast<M::Handle>(fixture),"scatter owner");fixture->requests.push_back({address,size,output,received});if(received)*received=0;return 1;
}
std::int32_t execute(M::Handle handle,std::uint32_t flags){
    check(handle==reinterpret_cast<M::Handle>(fixture)&&flags==0x1234,"execute inputs");
    for(auto request:fixture->requests){
        auto found=fixture->data.find(request.address);check(found!=fixture->data.end(),"undeclared read");++reads;
        const auto bytes=std::min<std::size_t>(request.size,found->second.size());if(bytes)std::memcpy(request.output,found->second.data(),bytes);if(request.received)*request.received=static_cast<std::uint32_t>(bytes);
    }
    return 1;
}
std::int32_t clear(M::Handle handle,std::uint32_t pid,std::uint32_t flags){check(handle==reinterpret_cast<M::Handle>(fixture)&&pid==123&&flags==0,"clear inputs");fixture->requests.clear();return 1;}
template<class T>void input(std::uint64_t address,std::size_t off,T value){auto& data=fixture->data.at(address);check(off+sizeof value<=data.size(),"input range");std::memcpy(data.data()+off,&value,sizeof value);}
void floats(std::uint64_t address,std::size_t off,std::initializer_list<float> values){for(auto v:values){input(address,off,v);off+=4;}}
void bytes(std::uint64_t address,std::size_t n){fixture->data[address]=std::vector<std::uint8_t>(n);}
void source(unsigned count){bytes(0x110000+416,24);input(0x110000+416,0,count);input(0x110000+416,4,count);input(0x110000+416,8,std::uint64_t{0x120000});input(0x110000+416,16,std::uint64_t{0x130000});}
void pairs(bool both){bytes(0x130000,both?32:16);input(0x130000,0,std::uint64_t{both?0x500000ull:0x510000ull});input(0x130000,8,std::uint64_t{both?0x700000ull:0x710000ull});if(both){input(0x130000,16,std::uint64_t{0x510000});input(0x130000,24,std::uint64_t{0x710000});}source(both?2:1);}
void body(std::uint64_t address,float x){bytes(address,112);input(address,0,std::uint64_t{0xc00000});floats(address,48,{0,0,0,1,x,100,0});floats(address,80,{0,0,0,1,0,0,0});}
void shape(std::uint64_t address,std::uint64_t mesh){bytes(address,160);floats(address,64,{0,0,0,1,0,0,0});input(address,96,std::uint8_t{3});input(address,104,std::uint32_t{5});floats(address,108,{1,1,1,0,0,0,1});input(address,144,mesh);}
void mesh(std::uint64_t address,std::uint64_t vertices,std::uint64_t indices,float z){
    bytes(address,96);input(address,16,std::uint64_t{0xc00000});input(address,24,std::uint32_t{1});input(address,32,std::uint32_t{4});input(address,36,std::uint32_t{2});input(address,40,vertices);input(address,48,indices);floats(address,68,{100,100,100});
    bytes(vertices,48);floats(vertices,0,{0,0,z,2,0,z,0,2,z,2,2,z});bytes(indices,24);std::uint32_t values[]{0,1,2,2,1,3};std::memcpy(fixture->data.at(indices).data(),values,24);
}
void hit(G::ScenePair& scenes,G::Intersect intersect,float x,bool expected,float z){
    const float from[]{x+.25f,100.4f,10.f},to[]{x+.25f,100.4f,-10.f};G::RayHit result{};G::raycast(from,to,result,false,scenes,intersect,{0,0,0});++rays;
    check((result.words[18]!=0xffffffffu)==expected,"ray presence");if(expected){float t;std::memcpy(&t,&result.words[8],4);check(std::fabs(t-(10.f-z)/20.f)<.0001f,"ray height");}
}
void run_case(bool dynamic,unsigned csr){
    Fixture f;fixture=&f;G::Memory memory{nullptr,allocate,release};G::MeshHeap heap{memory,resize};G::Cache cache{};G::WorkerScratch scratch{};G::Table transfers{};
    for(auto [t,size]:{std::pair{&cache.bindings,std::size_t{40}},std::pair{&cache.bodies,std::size_t{144}},std::pair{&cache.shapes,std::size_t{480}},std::pair{&cache.meshes,std::size_t{312}},std::pair{&transfers,std::size_t{88}}})G::initialize_table(*t,size,memory);
    G::initialize_geometry_worker_scratch(scratch,memory);G::WorkerCycleApi api{};check(G::bind_geometry_worker_cycle(api),"bind cycle");
    const auto& e=E::exports();auto* device=e.get<E::NewDevice>(E::Export::rtcNewDevice)(nullptr);check(device!=nullptr,"device");G::ScenePair scenes{};scenes.scenes[0]=api.mesh.build.new_scene(device);scenes.scenes[1]=scenes.scenes[0];api.mesh.build.scene_flags(scenes.scenes[0],1);api.mesh.build.scene_quality(scenes.scenes[0],0);api.mesh.build.commit_scene(scenes.scenes[0]);
    G::Intersect intersect=nullptr;G::OcclusionApi occlusion{};check(E::bind_queries(intersect,occlusion),"bind queries");
    M::System system{};system.operations[0].prepare_read=prepare;system.operations[0].execute_read=execute;system.operations[0].clear=clear;
    M::Scatter scatter{reinterpret_cast<M::Handle>(&f),0,0};std::uint16_t option=0x1234;std::uint32_t pid=123,random=0x34567890;
    G::SourceReader reader{scatter,system,option,pid};G::SourceRoots roots{{0x100000,0},1};G::SourceLists lists{};G::Publication publication{};publication.distance_squared=100000000.f;
    G::WorkerCycleContext context{scratch,cache,transfers,reader,roots,lists,0x2450,dynamic,publication,random,device,scenes.scenes[0],scenes.locks[0],memory,heap,api};
    const auto descriptor=0x100000+0x2450+(dynamic?48:0);bytes(descriptor,48);input(descriptor,0,std::uint64_t{0x110000});input(descriptor,40,std::uint32_t{1});input(descriptor,44,std::uint32_t{1});
    pairs(true);body(0x700000,100);body(0x710000,200);shape(0x500000,0x800000);shape(0x510000,0x800000);mesh(0x800000,0xa00000,0xb00000,0);mesh(0x900000,0xa10000,0xb10000,5);
    _mm_setcsr(csr);
    auto step=[&](unsigned index,const char* name){phase=std::string(dynamic?"dynamic":"static")+":"+name;G::run_geometry_worker_cycle(context,100000+12000*index);++cycles;check(e.get<E::DeviceError>(E::Export::rtcGetDeviceError)(device)==0,"Embree error");check(f.requests.empty(),"read queue drained");};
    step(0,"new mesh and instances");check(cache.bodies.size==2&&cache.shapes.size==2&&cache.meshes.size==1,"initial cache");hit(scenes,intersect,100,true,0);hit(scenes,intersect,200,true,0);
    body(0x700000,1100);mesh(0x800000,0xa00000,0xb00000,3);step(1,"pose and shared payload update");hit(scenes,intersect,100,false,0);hit(scenes,intersect,1100,true,3);hit(scenes,intersect,200,true,3);
    shape(0x500000,0x900000);step(2,"shape mesh rebind");check(cache.meshes.size==2,"shared mesh retained");hit(scenes,intersect,1100,true,5);hit(scenes,intersect,200,true,3);
    pairs(false);step(3,"enumerated body removal");check(cache.bodies.size==1&&cache.shapes.size==1&&cache.meshes.size==1&&scratch.removal_reasons[0]==1,"stale cache removed");hit(scenes,intersect,1100,false,0);hit(scenes,intersect,200,true,3);
    source(0);step(4,"no sources retains cache");check(cache.bodies.size==1,"no-source retention");hit(scenes,intersect,200,true,3);
    source(1);f.data[0x710000].resize(96);step(5,"short body retains cached geometry");check(cache.bodies.size==1,"short-read retention");hit(scenes,intersect,200,true,3);
    body(0x710000,200);input(0x710000,0,std::uint64_t{0});step(6,"invalid body releases consumers");check(cache.bodies.size==0&&cache.shapes.size==0&&cache.meshes.size==0&&scratch.removal_reasons[2]==1,"invalid body cleanup");hit(scenes,intersect,200,false,0);
    body(0x710000,200);pairs(true);step(7,"reentry");check(cache.bodies.size==2&&cache.meshes.size==2,"reentry cache");hit(scenes,intersect,1100,true,5);hit(scenes,intersect,200,true,3);
    publication.camera={1000000.f,1000000.f,0.f};step(8,"distance eviction");check(cache.bodies.size==0&&cache.meshes.size==0&&scratch.removal_reasons[1]==2,"distance cleanup");hit(scenes,intersect,1100,false,0);hit(scenes,intersect,200,false,0);
    publication.camera={0,0,0};step(9,"expiry proximity reentry");check(cache.bodies.size==2,"expiry revisit");hit(scenes,intersect,1100,true,5);hit(scenes,intersect,200,true,3);
    G::cleanup_geometry_worker(cache,scratch.shape_expiry,scratch.pair_expiry,scenes.scenes[0],scenes.locks[0],memory,memory,api.cleanup);hit(scenes,intersect,1100,false,0);
    G::destroy_geometry_worker_scratch(scratch,memory);check(f.live.size()==10,"all scratch/payload allocations released");
    for(auto* t:{&cache.bindings,&cache.bodies,&cache.shapes,&cache.meshes,&transfers}){check(t->size==0,"final empty table");release(nullptr,t->buckets);release(nullptr,t->head);}
    check(f.live.empty(),"no owned allocations survive");api.cleanup.release_scene(scenes.scenes[0]);e.get<E::Release>(E::Export::rtcReleaseDevice)(device);
}
}
int main(int argc,char** argv){try{
    char name[256]{};DWORD count=sizeof name;check(GetComputerNameA(name,&count)&&std::string(name)=="PC-20260922EB2","EB2 only");check(argc==2&&E::load_checked(argv[1]).ready,"original runtime");
    for(bool dynamic:{false,true})for(unsigned csr:{0x1f80u,0x9fc0u})run_case(dynamic,csr);
    std::cout<<"{\"status\":\"PASS\",\"cases\":4,\"cycles\":"<<cycles<<",\"checks\":"<<checks<<",\"consumer_rays\":"<<rays<<",\"reader_requests\":"<<reads<<",\"scope\":\"full recovered post-gate geometry cycle;explicit reader inputs,real original Embree and SRW locks;not DMA or complete application\"}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
