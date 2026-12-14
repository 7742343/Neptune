// Private differential consumer. Does not run target code or substitute business logic.
#include "geometry_registration.hpp"
#include <cstdlib>
#include <map>
#include <memory>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace {
constexpr std::uint64_t H=0x7c000000000;
struct Arena {alignas(32) std::uint8_t bytes[0x800000];std::size_t used=0;std::map<void*,std::size_t> live;std::vector<std::array<std::uint64_t,3>> events;};
void* allocate(void* p,std::size_t n){auto& a=*static_cast<Arena*>(p);const auto offset=(a.used+15)&~std::size_t{15};a.used=offset+n;if(a.used>sizeof a.bytes)std::abort();auto* out=a.bytes+offset;a.live[out]=n;a.events.push_back({1,offset,n});return out;}
void release(void* p,void* value){auto& a=*static_cast<Arena*>(p);auto it=a.live.find(value);if(it==a.live.end())std::abort();a.events.push_back({2,static_cast<std::uint64_t>(static_cast<std::uint8_t*>(value)-a.bytes),it->second});a.live.erase(it);}
void normalize(std::uint8_t* p,std::size_t n,const Arena& a){const auto base=reinterpret_cast<std::uintptr_t>(a.bytes);for(std::size_t i=0;i+8<=n;i+=8){std::uint64_t v;std::memcpy(&v,p+i,8);if(v>=base&&v<=base+a.used){v=H+v-base;std::memcpy(p+i,&v,8);}}}
}
extern "C" __declspec(dllexport) std::uint32_t geometry_registration_probe(std::uint32_t mode,std::uint32_t n,std::uint32_t seed,float max_load,std::uint8_t* output){
    auto a=std::make_unique<Arena>();std::memset(a->bytes,0xa5,sizeof a->bytes);G::Memory m{a.get(),allocate,release};
    std::array<G::Table,2> tables;std::memset(tables.data(),0xa5,sizeof tables);const unsigned count=mode==0?2:1;
    std::vector<std::array<std::uint64_t,2>> returns;
    for(unsigned i=0;i<count;++i){G::initialize_table(tables[i],mode<2?88:40,m);if(mode)tables[i].max_load=max_load;}
    if(mode==0){
        G::register_geometry_indices(tables,m);
        // Only exclude original23DDC's never-initialized tail word. All helper
        // tests below compare caller-supplied payload padding without masking.
        for(auto& t:tables)for(auto* p=t.head->next;p!=t.head;p=p->next){auto& inner=reinterpret_cast<G::TransferGroup*>(p)->chunks;for(auto* q=inner.head->next;q!=inner.head;q=q->next)G::put<std::uint32_t>(*q,36,0);}
    }else for(std::uint32_t i=0;i<n;++i){
        const auto key=((i-i/7)*0x9e3779b1u)^seed;
        if(mode==1){const auto result=G::transfer_group(tables[0],key,m);returns.push_back({static_cast<std::uint64_t>(reinterpret_cast<std::uint8_t*>(result.first)-a->bytes),result.second});}
        else {const G::TransferPayload payload{reinterpret_cast<void*>(std::uintptr_t{0x12340000}+i*32),i*3,0xbeef0000u|i};const auto result=G::transfer_chunk(tables[0],key,payload,mode==3,m);returns.push_back({static_cast<std::uint64_t>(reinterpret_cast<std::uint8_t*>(result.first)-a->bytes),result.second});}
    }
    const std::uint32_t header[]{static_cast<std::uint32_t>(a->events.size()),static_cast<std::uint32_t>(a->live.size()),count,static_cast<std::uint32_t>(returns.size())};
    std::size_t offset=0;auto copy=[&](const void* p,std::size_t bytes,bool norm=false){std::memcpy(output+offset,p,bytes);if(norm)normalize(output+offset,bytes,*a);offset+=bytes;};
    copy(header,sizeof header);copy(a->events.data(),a->events.size()*24);copy(tables.data(),count*64,true);copy(returns.data(),returns.size()*16);
    for(auto [p,bytes]:a->live){const std::uint64_t entry[]{static_cast<std::uint64_t>(static_cast<std::uint8_t*>(p)-a->bytes),bytes};copy(entry,sizeof entry);copy(p,bytes,true);}
    return static_cast<std::uint32_t>(offset);
}
