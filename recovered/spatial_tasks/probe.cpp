#include "spatial_tasks.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <xmmintrin.h>
namespace P=neptune::spatial_tasks;
namespace R=neptune::frame_reads;
namespace {
constexpr std::uint64_t B=0x140000000,T=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    P::State s{};R::State r{};neptune::reference_tasks::State refs{};std::uint32_t mxcsr=0x1f80;std::uint8_t result=0;std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x80000);
    std::vector<Field> fields;std::uint64_t* events=nullptr;unsigned count=0,allocations=0;
    void schema(){
#define F(a,v) fields.push_back({B+(a),sizeof(v),&(v)})
        F(0x2876b0,r.time.milliseconds);F(0x2876c8,r.cache.generation);F(0x2a6f88,s.buckets);
        F(0x2a6f90,s.due);F(0x2a6f98,s.capacity);F(0x2a6f9c,s.due_count);F(0x2a6fac,s.expired);
        F(0x2a6fb0,s.all);F(0x2a6fb8,s.all_capacity);F(0x2a6fc0,s.keys);F(0x2a6fc8,s.key_capacity);
        F(0x2a6fcc,s.reference_generation);F(0x2a6f80,s.all_count);F(0x2a7950,s.generation_snapshot);
        F(0x2a5484,s.active);F(0x2a6fd0,s.phase);F(0x2a6fa0,s.index);F(0x2a6fa8,s.batch_size);F(0x2a6f10,refs.buckets);
#undef F
        fields.push_back({T,static_cast<std::uint32_t>(arena.size()),arena.data()});fields.push_back({T+0x90000,sizeof(result),&result});fields.push_back({T+0x90008,sizeof(mxcsr),&mxcsr});
    }
    std::uint64_t local(std::uint64_t v){for(const auto& f:fields)if(v>=f.address&&v-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.value)+v-f.address);return v;}
    std::uint64_t remote(std::uint64_t v){for(const auto& f:fields){auto base=reinterpret_cast<std::uintptr_t>(f.value);if(v>=base&&v-base<f.size)return f.address+v-base;}return v;}
    template<class X>void pointer(X*& p,bool to_local){auto v=reinterpret_cast<std::uintptr_t>(p);p=reinterpret_cast<X*>(to_local?local(v):remote(v));}
    void pointers(bool to_local){
        pointer(s.buckets,to_local);pointer(s.due,to_local);pointer(s.all,to_local);pointer(s.keys,to_local);pointer(refs.buckets,to_local);
        // Test arena uses non-aliasing scalar/address inputs. Translate pointer
        // words for nodes, references, pointer arrays and newly allocated nodes.
        for(unsigned off=0;off<arena.size();off+=8){auto* b=arena.data()+off;std::uint64_t v;std::memcpy(&v,b,8);v=to_local?local(v):remote(v);std::memcpy(b,&v,8);}
    }
    unsigned heap=0x40000;
    void* allocate(void* old,std::size_t size){
        if(size>0x10000||heap+size>arena.size())std::abort();
        auto* p=arena.data()+heap;heap+=static_cast<unsigned>((size+15)&~std::size_t(15));++allocations;
        for(auto v:std::array<std::uint64_t,4>{old?1u:0u,remote(reinterpret_cast<std::uintptr_t>(old)),size,remote(reinterpret_cast<std::uintptr_t>(p))})events[count++]=v;
        if(old){std::memmove(p,old,size);}else std::memset(p,0xcd,size);
        return p;
    }
};
void* allocate(void* c,std::size_t size){return static_cast<Context*>(c)->allocate(nullptr,size);}
void* reallocate(void* c,void* p,std::size_t size){return static_cast<Context*>(c)->allocate(p,size);}
}
extern "C" __declspec(dllexport) std::uint32_t spatial_tasks_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t spatial_tasks_probe(std::uint32_t op,std::uint8_t* bytes,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+off,f.size);off+=f.size;}
    c.pointers(true);P::Memory m{&c,allocate,reallocate};const auto csr=_mm_getcsr();_mm_setcsr(c.mxcsr);
    switch(op){case 0:P::prepare(c.s,c.r,m);break;case 1:P::compact(c.s,c.refs,m);break;case 2:c.result=P::begin(c.s,c.r,c.refs,m);break;default:std::abort();}
    _mm_setcsr(csr);c.pointers(false);off=0;for(const auto& f:c.fields){std::memcpy(bytes+off,f.value,f.size);off+=f.size;}
    return c.count;
}
