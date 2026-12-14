#include "reference_tasks.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace P=neptune::reference_tasks;
namespace R=neptune::frame_reads;
namespace {
constexpr std::uint64_t B=0x140000000,T=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    P::State s{};R::State r{};std::uint8_t result=0;std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x60000);
    std::uint64_t input_address=0,input_reference=0;
    std::vector<Field> fields;std::uint64_t* events=nullptr;unsigned count=0,allocations=0;
    void schema(){
#define F(a,v) fields.push_back({B+(a),sizeof(v),&(v)})
        F(0x2876c8,r.cache.generation);F(0x2a6f10,s.buckets);F(0x2a6f18,s.due);
        F(0x2a6eb8,s.capacity);F(0x2a6f20,s.due_count);F(0x2a6f30,s.expired);F(0x2a6eb4,s.alive);
        F(0x2a7948,s.generation_snapshot);F(0x2a5476,s.active);F(0x2a6f34,s.phase);F(0x2a6f24,s.index);F(0x2a6f2c,s.batch_size);
#undef F
        fields.push_back({T,static_cast<std::uint32_t>(arena.size()),arena.data()});fields.push_back({T+0x70000,sizeof(result),&result});
        fields.push_back({T+0x70008,sizeof(input_address),&input_address});fields.push_back({T+0x70010,sizeof(input_reference),&input_reference});
    }
    std::uint64_t local(std::uint64_t v){return v>=T&&v<T+arena.size()?reinterpret_cast<std::uintptr_t>(arena.data()+v-T):v;}
    std::uint64_t remote(std::uint64_t v){auto base=reinterpret_cast<std::uintptr_t>(arena.data());return v>=base&&v<base+arena.size()?T+v-base:v;}
    template<class X>void pointer(X*& p,bool to_local){auto v=reinterpret_cast<std::uintptr_t>(p);p=reinterpret_cast<X*>(to_local?local(v):remote(v));}
    void pointers(bool to_local){
        pointer(s.buckets,to_local);pointer(s.due,to_local);
        for(unsigned i=0;i<2112;++i)for(unsigned off:{0x18u,0x28u}){auto* b=arena.data()+i*0x30+off;std::uint64_t v;std::memcpy(&v,b,8);v=to_local?local(v):remote(v);std::memcpy(b,&v,8);}
        for(unsigned offset=0x30000;offset<0x60000;offset+=8){auto* b=arena.data()+offset;std::uint64_t v;std::memcpy(&v,b,8);v=to_local?local(v):remote(v);std::memcpy(b,&v,8);}
    }
    void* allocate(void* old,std::size_t size){
        if(size>0x10000||allocations>=2)std::abort();
        auto* p=arena.data()+0x40000+0x10000*allocations++;
        for(auto v:std::array<std::uint64_t,4>{old?1u:0u,remote(reinterpret_cast<std::uintptr_t>(old)),size,remote(reinterpret_cast<std::uintptr_t>(p))})events[count++]=v;
        if(old){std::memmove(p,old,size);}else std::memset(p,0xcd,size);
        return p;
    }
};
void* allocate(void* c,std::size_t size){return static_cast<Context*>(c)->allocate(nullptr,size);}
void* reallocate(void* c,void* p,std::size_t size){return static_cast<Context*>(c)->allocate(p,size);}
}
extern "C" __declspec(dllexport) std::uint32_t reference_tasks_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t reference_tasks_probe(std::uint32_t op,std::uint8_t* bytes,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+off,f.size);off+=f.size;}
    c.pointers(true);P::Memory m{&c,allocate,reallocate};
    switch(op){case 0:P::prepare(c.s,m);break;case 1:P::count(c.s);break;case 2:c.result=P::begin(c.s,c.r.cache.generation,m);break;
        case 3:P::insert(c.s,c.input_address,reinterpret_cast<const std::uint32_t*>(c.local(c.input_reference)),m);break;default:std::abort();}
    c.pointers(false);off=0;for(const auto& f:c.fields){std::memcpy(bytes+off,f.value,f.size);off+=f.size;}
    return c.count;
}
