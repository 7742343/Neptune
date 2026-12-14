// Private differential fixture; production reset code is linked unchanged.
#include "geometry_shutdown.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <memory>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace {
constexpr std::uint64_t H=0x7c000000000;
struct Arena {
    alignas(32) std::uint8_t bytes[0x200000];std::size_t used=0;
    std::map<void*,std::size_t> live;std::vector<std::array<std::uint64_t,3>> events;
};
void* allocate(void* p,std::size_t size){auto& a=*static_cast<Arena*>(p);const auto off=(a.used+15)&~std::size_t{15};a.used=off+size;if(a.used>sizeof a.bytes)std::abort();auto* out=a.bytes+off;a.live[out]=size;a.events.push_back({1,off,size});return out;}
void release(void* p,void* value){auto& a=*static_cast<Arena*>(p);const auto it=a.live.find(value);if(it==a.live.end())std::abort();a.events.push_back({2,static_cast<std::uint64_t>(static_cast<std::uint8_t*>(value)-a.bytes),it->second});a.live.erase(it);}
void init(G::Table& t,std::size_t node_size,std::uint64_t count,Arena& a){
    std::memset(&t,0xa5,sizeof(t));t.max_load=2.25f;t.size=0;t.mask=count-1;t.count=count;
    t.head=static_cast<G::Link*>(allocate(&a,node_size));t.head->next=t.head->previous=t.head;
    const auto bytes=count*16;auto* raw=allocate(&a,bytes+(bytes>=0x1000?0x27:0));
    t.buckets=static_cast<G::Link**>(raw);
    if(bytes>=0x1000){t.buckets=reinterpret_cast<G::Link**>((reinterpret_cast<std::uintptr_t>(raw)+0x27)&~std::uintptr_t{31});reinterpret_cast<void**>(t.buckets)[-1]=raw;}
    t.end=t.capacity=t.buckets+count*2;std::fill(t.buckets,t.end,t.head);
}
void append(G::Table& t,G::Link& n,std::uint32_t key){
    n.next=t.head;n.previous=t.head->previous;t.head->previous->next=&n;t.head->previous=&n;++t.size;
    const auto bucket=(G::hash32(key)&t.mask)*2;
    if(t.buckets[bucket]==t.head)t.buckets[bucket]=&n;
    t.buckets[bucket+1]=&n;
}
void normalize(std::uint8_t* data,std::size_t size,const Arena& a){
    const auto base=reinterpret_cast<std::uintptr_t>(a.bytes);
    for(std::size_t i=0;i+8<=size;i+=8){std::uint64_t v;std::memcpy(&v,data+i,8);if(v>=base&&v<=base+a.used){v=H+v-base;std::memcpy(data+i,&v,8);}}
}
}
extern "C" __declspec(dllexport) std::uint32_t geometry_transfer_reset_probe(
    std::uint32_t groups,std::uint32_t chunks,std::uint32_t buckets,std::uint32_t seed,std::uint8_t* output){
    auto a=std::make_unique<Arena>();std::memset(a->bytes,0xa5,sizeof a->bytes);G::Table table;
    init(table,sizeof(G::TransferGroup),8,*a);
    for(std::uint32_t i=0;i<groups;++i){
        auto* group=static_cast<G::TransferGroup*>(allocate(a.get(),sizeof(G::TransferGroup)));group->key=i;
        init(group->chunks,sizeof(G::TransferChunk),buckets,*a);append(table,group->link,i);
        std::vector<std::uint32_t> keys;for(std::uint32_t j=0;j<chunks;++j)keys.push_back(seed*31u+j*7u);
        std::stable_sort(keys.begin(),keys.end(),[&](auto x,auto y){return (G::hash32(x)&(buckets-1))<(G::hash32(y)&(buckets-1));});
        for(std::uint32_t j=0;j<chunks;++j){auto* chunk=static_cast<G::TransferChunk*>(allocate(a.get(),sizeof(G::TransferChunk)));chunk->key=keys[j];chunk->data=j%3?allocate(a.get(),(j%4+1)*7):nullptr;append(group->chunks,chunk->link,keys[j]);}
    }
    a->events.clear();G::reset_transfer_registry(table,{a.get(),allocate,release});
    const std::uint32_t header[]{static_cast<std::uint32_t>(a->events.size()),static_cast<std::uint32_t>(a->live.size())};
    std::memcpy(output,header,sizeof header);std::size_t offset=sizeof header;
    std::memcpy(output+offset,a->events.data(),a->events.size()*24);offset+=a->events.size()*24;
    std::memcpy(output+offset,&table,64);normalize(output+offset,64,*a);offset+=64;
    std::memcpy(output+offset,table.head,16);normalize(output+offset,16,*a);offset+=16;
    std::memcpy(output+offset,table.buckets,128);normalize(output+offset,128,*a);offset+=128;
    return static_cast<std::uint32_t>(offset);
}
