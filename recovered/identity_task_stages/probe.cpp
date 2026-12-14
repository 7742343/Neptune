#include "identity_task_stages.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <xmmintrin.h>
namespace P=neptune::identity_task_stages;
namespace R=neptune::frame_reads;
namespace {
constexpr std::uint64_t B=0x140000000,T=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    neptune::read_tasks::State tasks{};P::State stage{};neptune::object_task_reset::State cache{};neptune::memory::Batch batch{};neptune::memory::System system{};R::State r{};std::uint32_t mxcsr=0x1f80;std::uint64_t result=0;std::uint64_t query=0;std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x80000);
    std::vector<Field> fields;std::uint64_t* events=nullptr;unsigned count=0,allocations=0;
    void schema(){
#define F(a,v) fields.push_back({B+(a),sizeof(v),&(v)})
        F(0x2a5338,tasks.object.object);F(0x2a5444,tasks.object.mode_selector);F(0x291b97,r.chains.blocked);
        F(0x2a5d80,cache.large);F(0x2a5d08,cache.generation);F(0x2a542c,cache.phase);
        F(0x2a5cd8,cache.text);F(0x2a5ce4,cache.text_capacity);F(0x2a5ce0,cache.text_length);F(0x2a5cd4,cache.text_state);
        F(0x2a5cc8,stage.objects.address);F(0x2a5cd0,stage.objects.count);F(0x2a5ce8,stage.text.address);F(0x2a5cf0,stage.text.count);
        F(0x2a5cf8,stage.entries);F(0x2a5d00,stage.count);F(0x2a5d04,stage.capacity);F(0x2a5d6c,stage.index);
        F(0x2a5d10,stage.strings[0].address);F(0x2a5d18,stage.strings[0].count);F(0x2a5d20,stage.strings[1].address);F(0x2a5d28,stage.strings[1].count);F(0x2a5d30,stage.strings[2].address);F(0x2a5d38,stage.strings[2].count);
        F(0x2a5d90,stage.temporary);F(0x2a60d0,stage.cached);F(0x2a60d8,stage.output);F(0x28eff1,stage.diagnostic);F(0x291b96,stage.restrict_mode);
        F(0x287688,batch.scatter);F(0x287698,batch.count);
#undef F
        fields.push_back({T,static_cast<std::uint32_t>(arena.size()),arena.data()});fields.push_back({T+0x90000,sizeof(result),&result});fields.push_back({T+0x90008,sizeof(mxcsr),&mxcsr});fields.push_back({T+0x90010,sizeof(query),&query});
    }
    std::uint64_t local(std::uint64_t v){for(const auto& f:fields)if(v>=f.address&&v-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.value)+v-f.address);return v;}
    std::uint64_t remote(std::uint64_t v){for(const auto& f:fields){auto base=reinterpret_cast<std::uintptr_t>(f.value);if(v>=base&&v-base<f.size)return f.address+v-base;}return v;}
    template<class X>void pointer(X*& p,bool to_local){auto v=reinterpret_cast<std::uintptr_t>(p);p=reinterpret_cast<X*>(to_local?local(v):remote(v));}
    void pointers(bool to_local){
        pointer(stage.entries,to_local);pointer(cache.large,to_local);pointer(cache.text,to_local);pointer(stage.cached,to_local);pointer(stage.output,to_local);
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
void notice(void* user,const char16_t* message,const char16_t* value){
    auto& c=*static_cast<Context*>(user);std::size_t n=0;while(value[n])++n;
    for(auto v:std::array<std::uint64_t,8>{3,message==P::invalid_message()?B+0x173700:B+0x1737e8,c.remote(reinterpret_cast<std::uintptr_t>(value)),n,std::uint16_t(value[0]),0,0,0})c.events[c.count++]=v;
}
void* allocate(void* c,std::size_t size){return static_cast<Context*>(c)->allocate(nullptr,size);}
void* reallocate(void* c,void* p,std::size_t size){return static_cast<Context*>(c)->allocate(p,size);}
}
extern "C" __declspec(dllexport) std::uint32_t identity_task_stages_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t identity_task_stages_probe(std::uint32_t op,std::uint8_t* bytes,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+off,f.size);off+=f.size;}
    c.pointers(true);P::Memory m{&c,allocate,reallocate};current=&c;c.system.operations[0].prepare_read=scatter;c.system.operations[1].prepare_read=scatter;const auto csr=_mm_getcsr();_mm_setcsr(c.mxcsr);
    switch(op){case 0:P::prepare(c.cache,c.tasks,c.stage,{c.batch,c.system},m);break;case 1:P::consume(c.cache,c.tasks,c.r,c.stage,m,{&c,notice});break;case 2:c.result=c.remote(reinterpret_cast<std::uintptr_t>(P::lookup(c.cache,c.query)));break;case 3:c.result=c.remote(reinterpret_cast<std::uintptr_t>(P::insert(c.cache,c.query,m)));break;default:std::abort();}
    _mm_setcsr(csr);c.pointers(false);off=0;for(const auto& f:c.fields){std::memcpy(bytes+off,f.value,f.size);off+=f.size;}
    return c.count;
}
