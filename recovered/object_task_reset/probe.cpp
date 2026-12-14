#include "object_task_reset.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace P=neptune::object_task_reset;
namespace {
constexpr std::uint64_t B=0x140000000,T=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Inputs {std::uint64_t address,value;std::uint32_t event,size;};
struct Context {
    P::State s{};neptune::read_tasks::State task{};neptune::frame_reads::State frame{};
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x40000);Inputs input{};std::uint8_t result=0;
    std::vector<Field> fields;std::uint64_t* events=nullptr;unsigned count=0,calls=0;
    void schema(){
#define F(a,v) fields.push_back({B+(a),sizeof(v),&(v)})
        F(0x2876b0,frame.time.milliseconds);F(0x2a5338,task.object.object);F(0x20ad40,task.object.blocked);F(0x2a5444,task.object.mode_selector);
        F(0x2a5d40,frame.chains.roots);F(0x2a5d60,frame.chains.extra_root);F(0x2a5d3c,frame.chains.source_identity);
        F(0x2a5d68,frame.chains.extra_count);F(0x291b97,frame.chains.blocked);
        F(0x2a5d80,s.large);F(0x2a5d78,s.first);F(0x2a5d70,s.second);F(0x2a5416,s.flags);
        F(0x2a5f30,s.current);F(0x2a5415,s.available);F(0x2a5486,s.auxiliary_ready);F(0x2a70f0,s.auxiliary);
        F(0x2a5cd8,s.text);F(0x2a5ce4,s.text_capacity);F(0x2a5ce0,s.text_length);F(0x2a5cd4,s.text_state);
        F(0x2a5d08,s.generation);F(0x2a542c,s.phase);F(0x2a75f8,s.last_reset);F(0x20ad44,s.marker_a);F(0x20ad48,s.marker_b);
#undef F
        fields.push_back({T,static_cast<std::uint32_t>(arena.size()),arena.data()});fields.push_back({T+0x50000,sizeof(input),&input});fields.push_back({T+0x50040,sizeof(result),&result});
    }
    std::uint64_t local(std::uint64_t v){return v>=T&&v<T+arena.size()?reinterpret_cast<std::uintptr_t>(arena.data()+v-T):v;}
    std::uint64_t remote(std::uint64_t v){auto base=reinterpret_cast<std::uintptr_t>(arena.data());return v>=base&&v<base+arena.size()?T+v-base:v;}
    template<class X>void pointer(X*& p,bool to_local){auto v=reinterpret_cast<std::uintptr_t>(p);p=reinterpret_cast<X*>(to_local?local(v):remote(v));}
    void at(unsigned off,bool to_local){auto* b=arena.data()+off;std::uint64_t v;std::memcpy(&v,b,8);v=to_local?local(v):remote(v);std::memcpy(b,&v,8);}
    void pointers(bool to_local){
        pointer(s.large,to_local);pointer(s.first,to_local);pointer(s.second,to_local);pointer(s.text,to_local);
        for(unsigned i=0;i<132;++i)at(i*0x1a0+0x198,to_local);
        for(unsigned i=0;i<128;++i)at(0x20000+i*0x1a0+0x198,to_local);
        for(unsigned i=0;i<132;++i)at(0x12000+i*0x18+0x10,to_local);
        for(unsigned i=0;i<260;++i)at(0x14000+i*0x18+0x10,to_local);
        for(unsigned i=0;i<128;++i)at(0x30000+i*0x18+0x10,to_local);
        for(unsigned i=0;i<256;++i)at(0x32000+i*0x18+0x10,to_local);
    }
    void event(std::uint64_t kind,std::uint64_t address,std::uint64_t size){
        events[count++]=kind;events[count++]=address;events[count++]=size;++calls;
        if(input.event==calls&&input.size){
            for(const auto& f:fields)if(input.address>=f.address&&input.address+input.size<=f.address+f.size){
                std::memcpy(static_cast<std::uint8_t*>(f.value)+input.address-f.address,&input.value,input.size);return;
            }
            std::abort();
        }
    }
    void* allocate(std::size_t size){
        unsigned offset;
        switch(size){case 0xd000:offset=0x20000;break;case 0xc00:offset=0x30000;break;case 0x1800:offset=0x32000;break;case 0xe8:offset=0x34000;break;default:std::abort();}
        auto* p=arena.data()+offset;std::memset(p,0xcd,size);event(1,T+offset,size);return p;
    }
};
void* allocate(void* p,std::size_t size){return static_cast<Context*>(p)->allocate(size);}
void release(void* p,void* v){auto& c=*static_cast<Context*>(p);c.event(2,c.remote(reinterpret_cast<std::uintptr_t>(v)),0);}
}
extern "C" __declspec(dllexport) std::uint32_t object_task_reset_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t object_task_reset_probe(std::uint32_t op,std::uint8_t* bytes,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+off,f.size);off+=f.size;}
    c.pointers(true);P::Memory m{&c,allocate,release};
    switch(op){case 0:P::reset_first(c.s,m);break;case 1:P::reset_second(c.s,m);break;case 2:P::reset(c.s,c.task,c.frame,m);break;
        case 3:P::expire(c.s,c.task,c.frame,m);break;case 4:c.result=P::begin(c.s,c.task,c.frame,m);break;default:std::abort();}
    c.pointers(false);off=0;for(const auto& f:c.fields){std::memcpy(bytes+off,f.value,f.size);off+=f.size;}
    return c.count;
}
