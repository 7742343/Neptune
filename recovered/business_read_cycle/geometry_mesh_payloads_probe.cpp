// Explicit, caller-owned normalized table/heap input; no target process/DMA.
#include "geometry_mesh_reads.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <map>
#include <memory>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace {
constexpr std::uint64_t H=0x7c000000000;
struct Arena {alignas(32) std::uint8_t bytes[0x200000];std::size_t used;std::map<void*,std::size_t> live;std::vector<std::array<std::uint64_t,3>> events;std::vector<std::array<std::uint64_t,5>> calls;};
void* allocate(void* p,std::size_t n){auto& a=*static_cast<Arena*>(p);const auto offset=(a.used+15)&~std::size_t{15};a.used=offset+n;if(a.used>sizeof a.bytes)std::abort();auto* out=a.bytes+offset;a.live[out]=n;a.events.push_back({1,offset,n});return out;}
void* allocate_payload(void* p,std::size_t n){auto* out=allocate(p,n);static_cast<Arena*>(p)->events.back()[0]=3;return out;}
void release(void* p,void* value){auto& a=*static_cast<Arena*>(p);auto it=a.live.find(value);if(it==a.live.end())std::abort();a.events.push_back({2,static_cast<std::uint64_t>(static_cast<std::uint8_t*>(value)-a.bytes),it->second});a.live.erase(it);}
void relocate(std::uint8_t* p,std::size_t n,std::uint64_t from,std::uint64_t to,std::size_t used){for(std::size_t i=0;i+8<=n;i+=8){std::uint64_t v;std::memcpy(&v,p+i,8);if(v>=from&&v<=from+used){v=to+v-from;std::memcpy(p+i,&v,8);}}}
namespace M=neptune::memory;
struct Request {std::uint64_t address;std::uint32_t size;void* data;std::uint32_t* received;};
struct Reader {Arena* arena;const std::uint64_t* cfg;std::uint16_t option;std::uint32_t pid;std::vector<Request> requests;};
thread_local Reader* reader;
std::int32_t prepare(M::Handle h,std::uint64_t address,std::uint32_t size,void* data,std::uint32_t* received){
    auto& r=*reader;r.arena->calls.push_back({1,h,address,size,static_cast<std::uint64_t>(static_cast<std::uint8_t*>(data)-r.arena->bytes)});
    r.requests.push_back({address,size,data,received});if(r.cfg[7]&1)r.option=0x8001;return 0;
}
std::int32_t execute(M::Handle h,std::uint32_t flags){
    auto& r=*reader;r.arena->calls.push_back({2,h,flags,0,0});
    for(auto& q:r.requests){const auto count=r.cfg[6]==0?q.size:r.cfg[6]==1?q.size-1:r.cfg[6]==2?0:q.size+1;
        auto* bytes=static_cast<std::uint8_t*>(q.data);for(unsigned i=0;i<std::min(count,q.size);++i)bytes[i]=static_cast<std::uint8_t>((q.address>>12)+i*37);
        *q.received=count;
    }
    if(r.cfg[7]&2)r.pid=0xabcdef98;
    return 0;
}
std::int32_t clear(M::Handle h,std::uint32_t pid,std::uint32_t flags){reader->arena->calls.push_back({3,h,pid,flags,0});return 0;}

}
extern "C" __declspec(dllexport) std::uint32_t geometry_mesh_payloads_probe(const std::uint8_t* seed,std::uint32_t used,const std::uint64_t* live,std::uint32_t live_count,const std::uint64_t* cfg,std::uint8_t* output){
    auto a=std::make_unique<Arena>();std::memset(a->bytes,0xa5,sizeof a->bytes);if(used>sizeof a->bytes)std::abort();a->used=used;std::memcpy(a->bytes,seed,used);
    const auto native=reinterpret_cast<std::uintptr_t>(a->bytes);relocate(a->bytes,used,H,native,used);
    for(std::uint32_t i=0;i<live_count;++i)a->live[a->bytes+live[i*2]]=live[i*2+1];
    auto* t=reinterpret_cast<G::Table*>(a->bytes);const G::Memory memory{a.get(),allocate,release};
    Reader state{a.get(),cfg,static_cast<std::uint16_t>(cfg[3]),static_cast<std::uint32_t>(cfg[4]),{}};reader=&state;
    neptune::memory::System system{};system.optimization=static_cast<unsigned>(cfg[2]);
    for(auto& op:system.operations){op.prepare_read=prepare;op.execute_read=execute;op.clear=clear;}
    neptune::memory::Scatter scatter{cfg[5],static_cast<unsigned>(cfg[2]),static_cast<unsigned>(cfg[2])};
    const G::SourceReader source{scatter,system,state.option,state.pid};
    const G::Memory payloads{a.get(),allocate_payload,release};G::read_geometry_mesh_payloads(t[0],t[1],source,memory,payloads);
    const std::uint32_t header[]{static_cast<std::uint32_t>(a->events.size()),static_cast<std::uint32_t>(a->live.size()),2,0};
    std::size_t offset=0;auto copy=[&](const void* p,std::size_t n,bool norm=false){std::memcpy(output+offset,p,n);if(norm)relocate(output+offset,n,native,H,a->used);offset+=n;};
    copy(header,sizeof header);copy(a->events.data(),a->events.size()*24);const std::uint32_t api_header[]{static_cast<std::uint32_t>(a->calls.size()),state.option,state.pid,0};
    copy(api_header,sizeof api_header);copy(a->calls.data(),a->calls.size()*40);copy(t,2*sizeof(G::Table),true);
    for(auto [p,n]:a->live){const std::uint64_t entry[]{static_cast<std::uint64_t>(static_cast<std::uint8_t*>(p)-a->bytes),n};copy(entry,sizeof entry);copy(p,n,true);}
    return static_cast<std::uint32_t>(offset);
}
