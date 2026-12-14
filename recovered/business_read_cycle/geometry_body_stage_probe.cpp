// Explicit, caller-owned normalized table/heap input; no target process/DMA.
#include "geometry_body_stage.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <map>
#include <memory>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace {
constexpr std::uint64_t H=0x7c000000000;
struct Arena {alignas(32) std::uint8_t bytes[0x200000];std::size_t used;std::map<void*,std::size_t> live;std::vector<std::array<std::uint64_t,3>> events;};
void* allocate(void* p,std::size_t n){auto& a=*static_cast<Arena*>(p);const auto offset=(a.used+15)&~std::size_t{15};a.used=offset+n;if(a.used>sizeof a.bytes)std::abort();auto* out=a.bytes+offset;a.live[out]=n;a.events.push_back({1,offset,n});return out;}
void release(void* p,void* value){auto& a=*static_cast<Arena*>(p);auto it=a.live.find(value);if(it==a.live.end())std::abort();a.events.push_back({2,static_cast<std::uint64_t>(static_cast<std::uint8_t*>(value)-a.bytes),it->second});a.live.erase(it);}
void relocate(std::uint8_t* p,std::size_t n,std::uint64_t from,std::uint64_t to,std::size_t used){for(std::size_t i=0;i+8<=n;i+=8){std::uint64_t v;std::memcpy(&v,p+i,8);if(v>=from&&v<=from+used){v=to+v-from;std::memcpy(p+i,&v,8);}}}
}
extern "C" __declspec(dllexport) std::uint32_t geometry_body_stage_probe(const std::uint8_t* seed,std::uint32_t used,const std::uint64_t* live,std::uint32_t live_count,const std::uint64_t* cfg,std::uint8_t* output){
    auto a=std::make_unique<Arena>();std::memset(a->bytes,0xa5,sizeof a->bytes);if(used>sizeof a->bytes)std::abort();a->used=used;std::memcpy(a->bytes,seed,used);
    const auto native=reinterpret_cast<std::uintptr_t>(a->bytes);relocate(a->bytes,used,H,native,used);
    for(std::uint32_t i=0;i<live_count;++i)a->live[a->bytes+live[i*2]]=live[i*2+1];
    auto* t=reinterpret_cast<G::Table*>(a->bytes);const G::Memory memory{a.get(),allocate,release};
    (void)cfg;G::prepare_geometry_bodies(t[4],t[1],t[0],memory);
    const std::uint32_t header[]{static_cast<std::uint32_t>(a->events.size()),static_cast<std::uint32_t>(a->live.size()),6,0};
    std::size_t offset=0;auto copy=[&](const void* p,std::size_t n,bool norm=false){std::memcpy(output+offset,p,n);if(norm)relocate(output+offset,n,native,H,a->used);offset+=n;};
    copy(header,sizeof header);copy(a->events.data(),a->events.size()*24);copy(t,6*sizeof(G::Table),true);
    for(auto [p,n]:a->live){const std::uint64_t entry[]{static_cast<std::uint64_t>(static_cast<std::uint8_t*>(p)-a->bytes),n};copy(entry,sizeof entry);copy(p,n,true);}
    return static_cast<std::uint32_t>(offset);
}
namespace reads {
namespace M=neptune::memory;
struct Request {std::uint64_t address;std::uint32_t size;void* data;std::uint32_t* received;};
struct State {std::uint8_t* packet;G::BodyRequest* nodes;std::uint16_t option;std::uint32_t pid;unsigned origin_index=0;std::vector<Request> requests;std::vector<std::array<std::uint64_t,5>> events;};
thread_local State* state;
template<class T>T get(unsigned off){T value;std::memcpy(&value,state->packet+off,sizeof value);return value;}
std::int32_t prepare(M::Handle h,std::uint64_t address,std::uint32_t size,void* data,std::uint32_t* received){
    const auto off=size==8?0:static_cast<std::uint8_t*>(data)-reinterpret_cast<std::uint8_t*>(state->nodes);
    state->events.push_back({1,h,address,size,static_cast<std::uint64_t>(off)});state->requests.push_back({address,size,data,received});
    if(get<std::uint16_t>(18)&1)state->option=0x8001;
    return 0;
}
std::int32_t execute(M::Handle h,std::uint32_t flags){
    state->events.push_back({2,h,flags,0,0});
    for(const auto& r:state->requests){
        unsigned source,count;
        if(r.size==8){
            if(r.address!=get<std::uint64_t>(32)||state->origin_index>=20)std::abort();
            source=4096+state->origin_index++*16;count=get<std::uint32_t>(source+8);
        }else{
            const auto i=(r.address-0x500000)/4096;if(i>=get<std::uint32_t>(8)||r.size!=112)std::abort();
            source=256+static_cast<unsigned>(i)*112;count=get<std::uint32_t>(64+static_cast<unsigned>(i)*4);
        }
        std::memcpy(r.data,state->packet+source,std::min(count,r.size));*r.received=count;
    }
    if(get<std::uint16_t>(18)&2)state->pid=0xabcdef98;
    return 0;
}
std::int32_t clear(M::Handle h,std::uint32_t pid,std::uint32_t flags){state->events.push_back({3,h,pid,flags,0});state->requests.clear();return 0;}
}
extern "C" __declspec(dllexport) std::uint32_t geometry_body_reads_probe(std::uint8_t* packet,std::uint8_t* bytes,std::uint64_t* trace){
    reads::State test{};reads::state=&test;test.packet=packet;test.option=reads::get<std::uint16_t>(16);test.pid=reads::get<std::uint32_t>(12);
    const auto n=reads::get<std::uint32_t>(8);if(n>32)std::abort();
    std::array<G::BodyRequest,33> nodes;test.nodes=nodes.data();std::memcpy(nodes.data(),bytes,(n+1)*160);
    const auto native=reinterpret_cast<std::uintptr_t>(nodes.data());
    for(unsigned i=0;i<=n;++i)relocate(reinterpret_cast<std::uint8_t*>(&nodes[i]),16,H,native,(n+1)*160);
    G::Table table{};table.head=&nodes[0].link;table.size=n;
    neptune::memory::System api{};api.optimization=reads::get<std::uint32_t>(4);
    for(auto& ops:api.operations){ops.prepare_read=reads::prepare;ops.execute_read=reads::execute;ops.clear=reads::clear;}
    neptune::memory::Scatter scatter{reads::get<std::uint64_t>(24),reads::get<std::uint32_t>(4),reads::get<std::uint32_t>(4)};
    const G::SourceReader reader{scatter,api,test.option,test.pid};const auto member=reads::get<std::uint64_t>(32);std::array<float,3> origin;std::memcpy(origin.data(),packet+48,12);
    const std::uint32_t complete=G::read_geometry_bodies(reader,member,table,origin)?1u:0u;
    for(unsigned i=0;i<=n;++i)relocate(reinterpret_cast<std::uint8_t*>(&nodes[i]),16,native,H,(n+1)*160);
    std::memcpy(bytes,nodes.data(),(n+1)*160);std::memcpy(packet+16,&test.option,2);std::memcpy(packet+12,&test.pid,4);std::memcpy(packet+48,origin.data(),12);std::memcpy(packet+60,&complete,4);
    std::memcpy(trace,test.events.data(),test.events.size()*40);return static_cast<std::uint32_t>(test.events.size()*5);
}
