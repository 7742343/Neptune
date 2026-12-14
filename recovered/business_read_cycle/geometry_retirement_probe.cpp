// Explicit, caller-owned normalized table/heap input; no target process/DMA.
#include "geometry_instance_retire.hpp"
#include "geometry_retirement.hpp"
#include <xmmintrin.h>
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
extern "C" __declspec(dllexport) std::uint32_t geometry_retirement_probe(const std::uint8_t* seed,std::uint32_t used,const std::uint64_t* live,std::uint32_t live_count,const std::uint64_t* cfg,std::uint8_t* output){
    auto a=std::make_unique<Arena>();std::memset(a->bytes,0xa5,sizeof a->bytes);if(used>sizeof a->bytes)std::abort();a->used=used;std::memcpy(a->bytes,seed,used);
    const auto native=reinterpret_cast<std::uintptr_t>(a->bytes);relocate(a->bytes,used,H,native,used);
    for(std::uint32_t i=0;i<live_count;++i)a->live[a->bytes+live[i*2]]=live[i*2+1];
    auto* t=reinterpret_cast<G::Table*>(a->bytes);const G::Memory memory{a.get(),allocate,release};
    auto& detached=*reinterpret_cast<G::DetachedInstances*>(a->bytes+448);
    auto& reasons=*reinterpret_cast<std::array<std::uint64_t,3>*>(a->bytes+480);
    auto& it=*reinterpret_cast<G::Link**>(a->bytes+512);
    auto& retired=*reinterpret_cast<G::RetiredMeshPayloads*>(a->bytes+544);
    if(cfg[0]==0)G::retire_geometry_instance(t[0],t[1],*reinterpret_cast<G::Shape*>(a->bytes+cfg[3]),it,detached,reasons,static_cast<std::uint8_t>(cfg[1]),memory);
    else if(cfg[0]==1){
        const float origin[]{std::bit_cast<float>(static_cast<std::uint32_t>(cfg[3])),std::bit_cast<float>(static_cast<std::uint32_t>(cfg[4])),std::bit_cast<float>(static_cast<std::uint32_t>(cfg[5]))};
        G::select_cached_geometry_instances({t[0],t[1],t[2],t[3],t[4],t[5]},detached,reasons,cfg[2]!=0,cfg[1],origin,std::bit_cast<float>(static_cast<std::uint32_t>(cfg[6])),memory);
    }
    else if(cfg[0]==2)G::copy_mesh_payload(a->bytes+1024,a->bytes+cfg[2],memory);
    else if(cfg[0]==3)G::grow_retired_mesh_payloads(retired,cfg[1],a->bytes+cfg[2],memory);
    else if(cfg[0]==4)it=G::erase_mesh_entry(t[6],reinterpret_cast<G::Mesh*>(it),memory);
    else G::clear_retired_mesh_payloads(retired,memory);
    const std::uint32_t header[]{static_cast<std::uint32_t>(a->events.size()),static_cast<std::uint32_t>(a->live.size()),4,0};
    std::size_t offset=0;auto copy=[&](const void* p,std::size_t n,bool norm=false){std::memcpy(output+offset,p,n);if(norm)relocate(output+offset,n,native,H,a->used);offset+=n;};
    copy(header,sizeof header);copy(a->events.data(),a->events.size()*24);copy(t,1408,true);
    for(auto [p,n]:a->live){const std::uint64_t entry[]{static_cast<std::uint64_t>(static_cast<std::uint8_t*>(p)-a->bytes),n};copy(entry,sizeof entry);copy(p,n,true);}
    return static_cast<std::uint32_t>(offset);
}