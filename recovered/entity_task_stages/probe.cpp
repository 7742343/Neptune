#include "entity_task_stages.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <xmmintrin.h>
namespace P=neptune::entity_task_stages;
namespace R=neptune::frame_reads;
namespace {
constexpr std::uint64_t B=0x140000000,T=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    neptune::read_tasks::State tasks{};P::State stage{};neptune::memory::Batch batch{};neptune::memory::System system{};R::State r{};std::uint32_t mxcsr=0x1f80;std::uint8_t result=0;std::uint64_t query=0;std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x80000);
    std::vector<Field> fields;std::uint64_t* events=nullptr;unsigned count=0,allocations=0;
    void schema(){
#define F(a,v) fields.push_back({B+(a),sizeof(v),&(v)})
        F(0x2a64c8,tasks.entity.root);F(0x2a5385,tasks.entity.phase);F(0x2a5410,tasks.entity.generation);
        F(0x2a53a8,stage.list.address);F(0x2a53b0,stage.list.count);F(0x2a53b8,stage.entries);F(0x2a53c0,stage.kinds);
        F(0x2a53c8,stage.capacity);F(0x2a53cc,stage.index);F(0x2a53d0,stage.pending);F(0x2a53e0,stage.identifiers);
        F(0x2a53e8,stage.first);F(0x2a53f0,stage.second);F(0x2a53f8,stage.first_level);F(0x2a5400,stage.first_result);F(0x2a5408,stage.second_result);
        F(0x2a5384,stage.mask);F(0x2a52fe,stage.unknown);F(0x2a52ff,stage.requests);F(0x2a5418,stage.cache);
        F(0x287688,batch.scatter);F(0x287698,batch.count);
#undef F
        fields.push_back({T,static_cast<std::uint32_t>(arena.size()),arena.data()});fields.push_back({T+0x90000,sizeof(result),&result});fields.push_back({T+0x90008,sizeof(mxcsr),&mxcsr});fields.push_back({T+0x90010,sizeof(query),&query});
    }
    std::uint64_t local(std::uint64_t v){for(const auto& f:fields)if(v>=f.address&&v-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.value)+v-f.address);return v;}
    std::uint64_t remote(std::uint64_t v){for(const auto& f:fields){auto base=reinterpret_cast<std::uintptr_t>(f.value);if(v>=base&&v-base<f.size)return f.address+v-base;}return v;}
    template<class X>void pointer(X*& p,bool to_local){auto v=reinterpret_cast<std::uintptr_t>(p);p=reinterpret_cast<X*>(to_local?local(v):remote(v));}
    void pointers(bool to_local){
        pointer(stage.entries,to_local);pointer(stage.kinds,to_local);pointer(stage.cache,to_local);
        // Test arena uses non-aliasing scalar/address inputs. Translate pointer
        // words for nodes, references, pointer arrays and newly allocated nodes.
        for(unsigned off=0;off<arena.size();off+=8){auto* b=arena.data()+off;std::uint64_t v;std::memcpy(&v,b,8);v=to_local?local(v):remote(v);std::memcpy(b,&v,8);}
    }
    unsigned heap=0x40000;
    void* allocate(void* old,std::size_t size){
        if(size>0x10000||heap+size>arena.size())std::abort();
        auto* p=arena.data()+heap;heap+=static_cast<unsigned>((size+15)&~std::size_t(15));++allocations;
        for(auto v:std::array<std::uint64_t,8>{old?1u:0u,remote(reinterpret_cast<std::uintptr_t>(old)),size,remote(reinterpret_cast<std::uintptr_t>(p)),0,0,0,0})events[count++]=v;
        if(old){std::memmove(p,old,size);}else std::memset(p,0xcd,size);
        return p;
    }
};
thread_local Context* current;
std::int32_t scatter(neptune::memory::Handle handle,std::uint64_t address,std::uint32_t size,void* out,std::uint32_t* done){
    auto& c=*current;for(auto v:std::array<std::uint64_t,8>{2,handle,address,size,c.remote(reinterpret_cast<std::uintptr_t>(out)),c.remote(reinterpret_cast<std::uintptr_t>(done)),c.batch.count,0})c.events[c.count++]=v;return 1;
}
void* allocate(void* c,std::size_t size){return static_cast<Context*>(c)->allocate(nullptr,size);}
void* reallocate(void* c,void* p,std::size_t size){return static_cast<Context*>(c)->allocate(p,size);}
}
extern "C" __declspec(dllexport) std::uint32_t entity_task_stages_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t entity_task_stages_probe(std::uint32_t op,std::uint8_t* bytes,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+off,f.size);off+=f.size;}
    c.pointers(true);P::Memory m{&c,allocate,reallocate};current=&c;c.system.operations[0].prepare_read=scatter;c.system.operations[1].prepare_read=scatter;const auto csr=_mm_getcsr();_mm_setcsr(c.mxcsr);
    switch(op){case 0:P::prepare(c.tasks,c.stage,{c.batch,c.system});break;case 1:P::consume(c.tasks,c.stage,m);break;case 2:c.result=P::cached_kind(c.stage,c.tasks.entity.generation,c.query);break;default:std::abort();}
    _mm_setcsr(csr);c.pointers(false);off=0;for(const auto& f:c.fields){std::memcpy(bytes+off,f.value,f.size);off+=f.size;}
    return c.count;
}
