#include "read_task_tables.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace P=neptune::read_task_tables;
namespace R=neptune::frame_reads;
namespace {
constexpr std::uint64_t B=0x140000000,T=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    P::Primary s{};R::State r{};std::uint8_t result=0;std::array<std::uint8_t,0x20000> arena{};
    std::vector<Field> fields;std::uint64_t* events=nullptr;unsigned count=0,allocations=0;
    void schema(){
#define F(a,v) fields.push_back({B+(a),sizeof(v),&(v)})
        F(0x2876b0,r.time.milliseconds);F(0x2876c8,r.cache.generation);F(0x2a6e70,s.buckets);
        F(0x2a6e78,s.due);F(0x2a6e80,s.capacity);F(0x2a6e84,s.due_count);F(0x2a6e94,s.expired);
        F(0x2a6e68,r.primary_count);F(0x2a6e98,r.primary);F(0x2a6ea0,s.all_capacity);
        F(0x2a7944,s.generation_snapshot);F(0x2a5475,s.active);F(0x2a6eb0,s.phase);F(0x2a6e88,s.index);F(0x2a6e90,s.batch_size);
#undef F
        fields.push_back({T,sizeof(arena),arena.data()});fields.push_back({T+0x30000,sizeof(result),&result});
    }
    std::uint64_t local(std::uint64_t v){return v>=T&&v<T+arena.size()?reinterpret_cast<std::uintptr_t>(arena.data()+v-T):v;}
    std::uint64_t remote(std::uint64_t v){auto base=reinterpret_cast<std::uintptr_t>(arena.data());return v>=base&&v<base+arena.size()?T+v-base:v;}
    template<class X>void pointer(X*& p,bool to_local){auto v=reinterpret_cast<std::uintptr_t>(p);p=reinterpret_cast<X*>(to_local?local(v):remote(v));}
    void pointers(bool to_local){
        pointer(s.buckets,to_local);pointer(s.due,to_local);pointer(r.primary,to_local);
        for(unsigned i=0;i<192;++i){auto* b=arena.data()+i*0x160+0x158;std::uint64_t v;std::memcpy(&v,b,8);v=to_local?local(v):remote(v);std::memcpy(b,&v,8);}
        for(unsigned offset=0x18000;offset<0x1c000;offset+=8){auto* b=arena.data()+offset;std::uint64_t v;std::memcpy(&v,b,8);v=to_local?local(v):remote(v);std::memcpy(b,&v,8);}
    }
    void* allocate(void* old,std::size_t size){
        if(size>0x1000||allocations>=2)std::abort();
        auto* p=arena.data()+0x1a000+0x1000*allocations++;
        for(auto v:std::array<std::uint64_t,4>{old?1u:0u,remote(reinterpret_cast<std::uintptr_t>(old)),size,remote(reinterpret_cast<std::uintptr_t>(p))})events[count++]=v;
        if(old){std::memmove(p,old,size);}else std::memset(p,0xcd,size);
        return p;
    }
};
void* allocate(void* c,std::size_t size){return static_cast<Context*>(c)->allocate(nullptr,size);}
void* reallocate(void* c,void* p,std::size_t size){return static_cast<Context*>(c)->allocate(p,size);}
}
extern "C" __declspec(dllexport) std::uint32_t read_task_tables_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t read_task_tables_probe(std::uint32_t op,std::uint8_t* bytes,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+off,f.size);off+=f.size;}
    c.pointers(true);P::Memory m{&c,allocate,reallocate};
    switch(op){case 0:P::prepare_primary(c.s,c.r,m);break;case 1:P::compact_primary(c.s,c.r,m);break;case 2:c.result=P::begin_primary(c.s,c.r,m);break;default:std::abort();}
    c.pointers(false);off=0;for(const auto& f:c.fields){std::memcpy(bytes+off,f.value,f.size);off+=f.size;}
    return c.count;
}
