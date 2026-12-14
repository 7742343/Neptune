#include "actor_consume.hpp"
#include <bit>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace Q=neptune::business_read_cycle;namespace O=neptune::object_catalog;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000,R=0x50000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;};
struct Input {std::uint64_t value,seed;std::uint32_t actor,api_result,fail_at,reserved;};
struct Context {
    neptune::frame_reads::State frame{};neptune::object_task_reset::State identities{};
    Q::ConsumeState state{};O::Pool names{};O::Remote remote{};Input input{};std::uint32_t result=0;
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x100000),target=std::vector<std::uint8_t>(0x40000);
    std::vector<Field> fields;std::uint64_t* events=nullptr;unsigned count=0,calls=0,heap=0x80000;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2876b0,frame.time.milliseconds);F(0x2a5d80,identities.large);F(0x2a5d78,identities.first);F(0x2a5d08,identities.generation);F(0x2a5f30,identities.current);
        F(0x28eff1,state.diagnostic);F(0x2a6ec0,state.health_xor);F(0x2a62be,state.damage_threshold);F(0x2a62c0,state.damage_interval);
        F(0x2a6480,names.root);F(0x2a6f00,names.directory);F(0x2a6f08,names.pages);F(0x28f038,remote.vmm);F(0x28f054,remote.pid);
#undef F
        fields.push_back({P,static_cast<std::uint32_t>(arena.size()),arena.data()});fields.push_back({P+0x110000,static_cast<std::uint32_t>(target.size()),target.data()});
        fields.push_back({P+0x1f0000,sizeof(input),&input});fields.push_back({P+0x1f0040,sizeof(result),&result});
    }
    std::uint64_t local(std::uint64_t v){for(const auto& f:fields)if(v>=f.address&&v-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.data)+v-f.address);return v;}
    std::uint64_t address(const void* value){const auto v=reinterpret_cast<std::uintptr_t>(value);for(const auto& f:fields){const auto p=reinterpret_cast<std::uintptr_t>(f.data);if(v>=p&&v-p<f.size)return f.address+v-p;}return v;}
    template<class T>void pointer(T*& p){p=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(p)));}
    void setup(){pointer(identities.large);pointer(identities.first);for(unsigned i=0;i<144;++i){pointer(identities.large[i].next);pointer(identities.first[i].next);identities.first[i].value=local(identities.first[i].value);}pointer(names.directory);pointer(names.pages);for(unsigned i=0;i<1024;++i)pointer(names.pages[i].entries);}
    void output(){for(auto& f:fields)for(unsigned i=0;i+8<=f.size;i+=8){auto* p=static_cast<std::uint8_t*>(f.data)+i;std::uint64_t v;std::memcpy(&v,p,8);v=address(reinterpret_cast<void*>(v));std::memcpy(p,&v,8);}}
    void event(std::initializer_list<std::uint64_t> values){for(auto v:values)events[count++]=v;}
    void* allocate(std::size_t size){if(heap+size>arena.size())std::abort();auto* out=arena.data()+heap;heap+=static_cast<unsigned>((size+15)&~std::size_t(15));std::memset(out,0xcd,size);event({2,size,address(out),0,0,0,0,0});return out;}
};
thread_local Context* ctx;
void* allocate(void* c,std::size_t size){return static_cast<Context*>(c)->allocate(size);}
void* reallocate(void*,void*,std::size_t){std::abort();}
void fail_fast(std::uint32_t){std::abort();}
std::int32_t read(neptune::memory::Handle vmm,std::uint32_t pid,std::uint64_t addr,void* out,std::uint32_t size,std::uint32_t* done,std::uint64_t flags){
    auto& c=*ctx;++c.calls;auto destination=c.address(out);
    if(!(destination>=P&&destination<P+0x200000)&&!(destination>=B&&destination<B+0x2700000))destination=0;
    c.event({1,vmm,pid,addr,destination,size,flags,c.calls});
    if(c.calls==c.input.fail_at||!c.input.api_result||addr<R||addr-R+size>c.target.size())return 0;
    std::memcpy(out,c.target.data()+addr-R,size);if(done)*done=size;return static_cast<std::int32_t>(c.input.api_result);
}
void emit(void* user,const Q::LogFormat& f,const Q::LogArgument* args,std::uint32_t n){
    auto& c=*static_cast<Context*>(user);c.event({3,f.rva,n});
    for(unsigned i=0;i<n;++i){const auto& a=args[i];c.event({static_cast<unsigned>(a.kind)});
        if(a.kind==Q::ArgumentKind::text8){const auto* p=reinterpret_cast<const std::uint8_t*>(a.bits);unsigned n=0;while(p[n])++n;c.event({n});for(unsigned j=0;j<n;++j)c.event({p[j]});}
        else if(a.kind==Q::ArgumentKind::text16){const auto* p=reinterpret_cast<const char16_t*>(a.bits);unsigned n=0;while(p[n])++n;c.event({n});for(unsigned j=0;j<n;++j)c.event({p[j]});}
        else c.event({a.bits});
    }
}
}
extern "C" __declspec(dllexport) unsigned actor_consume_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,off=0;for(const auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=off;off+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned actor_consume_probe(unsigned op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;for(auto& f:c.fields){std::memcpy(f.data,packet+off,f.size);off+=f.size;}c.setup();ctx=&c;
    c.remote.read=read;c.remote.fail_fast=fail_fast;O::Memory memory{&c,allocate,reallocate};Q::Log log{&c,emit};
    if(op==0)Q::actor_consume_first(*reinterpret_cast<Q::Actor*>(c.arena.data()+0x30000+c.input.actor*sizeof(Q::Actor)),c.frame,c.identities,c.state,c.names,c.remote,memory,log);
    else if(op==1)c.result=std::bit_cast<std::uint32_t>(Q::health_value(c.input.value,c.input.seed));else std::abort();
    c.output();off=0;for(const auto& f:c.fields){std::memcpy(packet+off,f.data,f.size);off+=f.size;}ctx=nullptr;return c.count;
}
