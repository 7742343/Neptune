#include "cluster_task_advance.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <xmmintrin.h>

namespace A=neptune::cluster_task_advance;
namespace Q=neptune::cluster_task_stages;
namespace K=neptune::cluster_tasks;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    K::State cluster{};Q::State stage{};A::State advance{};
    neptune::frame_reads::State frame{};neptune::reference_tasks::State references{};
    std::int32_t identifier=0;std::uint8_t result=0,retain=0;
    std::uint32_t mxcsr=0x1f80,heap=0xa0000,event_count=0;
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x100000);
    std::vector<Field> fields;std::vector<std::pair<void*,std::size_t>> allocations;
    std::uint64_t* events=nullptr;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2876b0,frame.time.milliseconds);F(0x209010,frame.time.frame_interval);
        F(0x2a7000,cluster.buckets);F(0x2a7108,cluster.due);F(0x2a7110,cluster.capacity);
        F(0x2a7114,cluster.due_count);F(0x2a7118,cluster.index);F(0x2a711c,stage.end);
        F(0x2a7120,cluster.batch_size);F(0x2a7128,cluster.all);F(0x2a7130,cluster.all_capacity);
        F(0x2a7138,cluster.keys);F(0x2a7140,cluster.key_capacity);F(0x2a7144,cluster.reference_generation);
        F(0x2a6ff8,cluster.all_count);F(0x2a6ffc,cluster.reference_count);F(0x2a6f10,references.buckets);
        F(0x2a7148,stage.classifications);F(0x2a7150,stage.classification_count);
        F(0x2a7154,advance.classification_capacity);F(0x2a7158,cluster.tertiary_index);
        F(0x2a715c,stage.classification_end);F(0x2a7160,stage.classification_batch);
        F(0x2a7164,advance.result_capacity);F(0x2a7168,cluster.secondary_index);
        F(0x2a7170,stage.addresses);F(0x2a7178,advance.owners);F(0x2a7180,stage.references);
        F(0x2a7188,stage.positions);F(0x2a7190,stage.index);F(0x2a7194,stage.result_end);
        F(0x2a7198,stage.batch);F(0x2a71a8,cluster.phase);
        F(0x2a5495,stage.no_lists);F(0x2a5496,stage.no_items);F(0x2a5497,stage.no_first_identifiers);
        F(0x2a7008,advance.primary_count);F(0x2a7010,advance.primary);
        F(0x2a7090,advance.secondary);F(0x2a70d0,advance.secondary_count);
        F(0x2a70d4,advance.primary_identifier);F(0x2a70d8,advance.primary_score);
        F(0x2a70dc,advance.secondary_identifier);F(0x2a70e0,advance.secondary_score);
#undef F
        fields.push_back({P,static_cast<std::uint32_t>(arena.size()),arena.data()});
        fields.push_back({P+0x1f0000,sizeof(identifier),&identifier});
        fields.push_back({P+0x1f0004,sizeof(result),&result});
        fields.push_back({P+0x1f0005,sizeof(retain),&retain});
        fields.push_back({P+0x1f0008,sizeof(mxcsr),&mxcsr});
        fields.push_back({P+0x1f0010,sizeof(heap),&heap});
    }
    std::uint64_t local(std::uint64_t value) const {
        for(const auto& f:fields)if(value>=f.address&&value-f.address<f.size)
            return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.value)+value-f.address);
        return value;
    }
    std::uint64_t address(const void* p) const {
        const auto value=reinterpret_cast<std::uintptr_t>(p);
        for(const auto& f:fields){const auto begin=reinterpret_cast<std::uintptr_t>(f.value);
            if(value>=begin&&value-begin<f.size)return f.address+value-begin;}
        return value;
    }
    template<class T>void pointer(T*& p){p=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(p)));}
    void setup(){
        pointer(cluster.buckets);pointer(cluster.due);pointer(cluster.all);pointer(cluster.keys);
        pointer(stage.classifications);pointer(stage.addresses);pointer(stage.references);pointer(stage.positions);
        pointer(advance.owners);pointer(references.buckets);
        // The reused task11 arena stores pointers in aligned words. Test scalar
        // addresses and bit patterns deliberately do not alias mapped pointers.
        for(unsigned off=0;off<arena.size();off+=8){std::uint64_t v;std::memcpy(&v,arena.data()+off,8);v=local(v);std::memcpy(arena.data()+off,&v,8);}
        allocations={{stage.classifications,std::size_t(std::max(0,advance.classification_capacity))*24},
            {stage.addresses,std::size_t(std::max(0,advance.result_capacity))*32},
            {cluster.due,std::size_t(std::max(0,cluster.capacity))*8},
            {cluster.all,std::size_t(std::max(0,cluster.all_capacity))*8},
            {cluster.keys,std::size_t(std::max(0,cluster.key_capacity))*24}};
    }
    void output(){
        for(auto& f:fields)for(unsigned off=0;off+8<=f.size;off+=8){
            auto* p=static_cast<std::uint8_t*>(f.value)+off;std::uint64_t v;std::memcpy(&v,p,8);
            v=address(reinterpret_cast<const void*>(v));std::memcpy(p,&v,8);
        }
    }
    void* allocate(bool resize,void* old,std::size_t size){
        if(size>arena.size()||std::size_t(heap)+size>arena.size())std::abort();
        auto* out=arena.data()+heap;heap+=static_cast<std::uint32_t>((size+15)&~std::size_t(15));
        const std::uint64_t data[]={resize?4u:2u,address(old),size,address(out),0,0,0,0};
        for(auto value:data)events[event_count++]=value;
        std::memset(out,0xcd,size);
        if(old){const auto it=std::find_if(allocations.begin(),allocations.end(),[old](const auto& v){return v.first==old;});
            if(it==allocations.end())std::abort();
            std::memmove(out,old,std::min(size,it->second));}
        allocations.emplace_back(out,size);return out;
    }
};
void* allocate(void* user,std::size_t size){return static_cast<Context*>(user)->allocate(false,nullptr,size);}
void* reallocate(void* user,void* old,std::size_t size){return static_cast<Context*>(user)->allocate(true,old,size);}
}
extern "C" __declspec(dllexport) std::uint32_t cluster_task_advance_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t cluster_task_advance_probe(std::uint32_t op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,packet+off,f.size);off+=f.size;}
    c.setup();A::Memory memory{&c,allocate,reallocate};const auto csr=_mm_getcsr();_mm_setcsr(c.mxcsr);
    switch(op){
    case 0:A::vote(c.advance,c.identifier);break;
    case 1:A::gather(c.cluster,c.stage,c.advance,memory);break;
    case 2:A::commit(c.cluster,c.frame);break;
    case 3:c.result=A::advance(c.cluster,c.stage,c.advance,c.frame,c.references,memory,&c.retain);break;
    default:std::abort();
    }
    _mm_setcsr(csr);c.output();off=0;
    for(const auto& f:c.fields){std::memcpy(packet+off,f.value,f.size);off+=f.size;}
    return c.event_count;
}
