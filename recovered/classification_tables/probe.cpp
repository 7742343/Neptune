#include "classification_tables.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace O=neptune::object_catalog;
namespace A=neptune::classification_tables;namespace M=neptune::memory;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000,R=0x50000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Inputs {std::uint32_t key,hash;std::uint64_t result;std::int32_t status;std::uint32_t capacity;std::uint64_t address;std::uint32_t fail_at,api_result;};
struct Context {
    O::State s{};O::Remote remote{};neptune::frame_reads::State frame{};neptune::auxiliary_tasks::State auxiliary{};neptune::spatial_tasks::State spatial{};neptune::cluster_tasks::State cluster{};neptune::secondary_tasks::State secondary{};neptune::read_task_tables::Primary primary{};M::Batch batch{};M::System system{};Inputs input{};std::uint8_t default_option=0;
    std::array<std::uint8_t,0x181> options{};
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x100000),target=std::vector<std::uint8_t>(0x40000);
    std::vector<Field> fields;std::uint64_t* events=nullptr;std::uint32_t count=0,calls=0;unsigned heap=0x80000;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6480,s.pool.root);F(0x2a6f00,s.pool.directory);F(0x2a6f08,s.pool.pages);F(0x2a7538,s.cache.buckets);
        F(0x28eff4,s.language);F(0x20ad5a,default_option);F(0x2a6200,options);F(0x28f038,remote.vmm);F(0x28f054,remote.pid);
        F(0x2876c8,frame.cache.generation);F(0x2a6788,frame.cache.buckets);F(0x2a6db0,auxiliary.buckets);
        F(0x2a6f88,spatial.buckets);F(0x2a7000,cluster.buckets);F(0x2a6f48,secondary.buckets);F(0x2a6e70,primary.buckets);
#undef F
        fields.push_back({P,static_cast<std::uint32_t>(arena.size()),arena.data()});
        fields.push_back({P+0x110000,static_cast<std::uint32_t>(target.size()),target.data()});
        fields.push_back({P+0x1f0000,sizeof(input),&input});
    }
    std::uint64_t local(std::uint64_t v){for(auto& f:fields)if(v>=f.address&&v-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.value)+v-f.address);return v;}
    std::uint64_t address(const void* p){
        auto v=reinterpret_cast<std::uintptr_t>(p);
        for(auto& f:fields){auto start=reinterpret_cast<std::uintptr_t>(f.value);if(v>=start&&v-start<f.size)return f.address+v-start;}
        static const auto bounds=[](){std::size_t count;auto* list=O::texts(count);std::uint64_t lo=~std::uint64_t(0),hi=0;for(std::size_t i=0;i<count;++i){auto value=reinterpret_cast<std::uintptr_t>(list[i].text);lo=std::min(lo,value);hi=std::max(hi,value);}return std::pair{lo,hi};}();
        if(v<bounds.first||v>bounds.second)return v;
        std::size_t n;const auto* texts=O::texts(n);
        for(std::size_t i=0;i<n;++i)if(p==texts[i].text)return B+texts[i].rva;
        return v;
    }
    template<class T>void pointer(T*& p){p=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(p)));}
    void setup(){
        pointer(frame.cache.buckets);pointer(auxiliary.buckets);pointer(spatial.buckets);pointer(cluster.buckets);pointer(secondary.buckets);pointer(primary.buckets);
        for(auto spec:std::array<std::array<unsigned,3>,6>{{{0x20000,68,0x80},{0x24000,20,0x18},{0x26000,68,0x48},{0x30000,260,0xc8},{0x40000,36,0x90},{0x44000,68,0x160}}}){
            for(unsigned i=0;i<spec[1];++i){auto* p=reinterpret_cast<void**>(arena.data()+spec[0]+i*spec[2]+spec[2]-8);pointer(*p);}
        }
        for(unsigned i=0;i<260;++i){auto* p=reinterpret_cast<void**>(arena.data()+0x30000+i*0xc8+0xb0);pointer(*p);}
        pointer(s.pool.directory);pointer(s.pool.pages);pointer(s.cache.buckets);s.options=options.data();s.default_option=&default_option;
        for(unsigned i=0;i<1040;++i)pointer(reinterpret_cast<O::Entry*>(arena.data())[i].next);
        for(unsigned i=0;i<1024;++i)pointer(s.pool.pages[i].entries);
    }
    void output(){
        for(auto& f:fields)for(unsigned off=0;off+8<=f.size;off+=8){
            auto* p=static_cast<std::uint8_t*>(f.value)+off;std::uint64_t value;std::memcpy(&value,p,8);value=address(reinterpret_cast<const void*>(value));std::memcpy(p,&value,8);
        }
    }
    void event(std::initializer_list<std::uint64_t> values){for(auto v:values)events[count++]=v;}
    void* allocate(std::size_t size){if(heap+size>arena.size())std::abort();auto* out=arena.data()+heap;heap+=static_cast<unsigned>((size+15)&~std::size_t(15));std::memset(out,0xcd,size);event({2,size,address(out),0,0,0,0,0});return out;}
};
thread_local Context* context;
void* allocate(void* c,std::size_t size){return static_cast<Context*>(c)->allocate(size);}
void* reallocate(void* user,void* old,std::size_t size){
    auto& c=*static_cast<Context*>(user);if(c.heap+size>c.arena.size())std::abort();auto* out=c.arena.data()+c.heap;c.heap+=static_cast<unsigned>((size+15)&~std::size_t(15));
    c.event({4,c.address(old),size,c.address(out),0,0,0,0});if(old)std::memmove(out,old,size);else std::memset(out,0xcd,size);return out;
}
void fail_fast(std::uint32_t){std::abort();}
std::int32_t read(neptune::memory::Handle vmm,std::uint32_t pid,std::uint64_t addr,void* out,std::uint32_t size,std::uint32_t* done,std::uint64_t flags){
    auto& c=*context;++c.calls;auto destination=c.address(out);
    if(!(destination>=P&&destination<P+0x200000)&&!(destination>=B&&destination<B+0x2700000))destination=0;
    c.event({1,vmm,pid,addr,destination,size,flags,c.calls});
    if(c.calls==c.input.fail_at||!c.input.api_result||addr<R||addr-R+size>c.target.size())return 0;
    std::memcpy(out,c.target.data()+addr-R,size);if(done)*done=size;return static_cast<std::int32_t>(c.input.api_result);
}


}
extern "C" __declspec(dllexport) void catalog_descriptor(std::uint32_t hash,std::uint64_t* out){
    const auto& d=O::descriptor(hash);Context c;
    const std::uint64_t data[]={d.kind,c.address(d.primary),c.address(d.secondary),d.color,d.payload,d.value_a,d.value_b,d.tag};std::memcpy(out,data,sizeof(data));
}
extern "C" __declspec(dllexport) std::uint32_t classification_tables_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;for(auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t classification_tables_probe(std::uint32_t op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;for(auto& f:c.fields){std::memcpy(f.value,packet+off,f.size);off+=f.size;}
    c.setup();context=&c;c.remote.read=read;c.remote.fail_fast=fail_fast;O::Memory m{&c,allocate,reallocate};A::Catalog catalog{c.s,c.remote,m};A::Tables tables{c.frame,c.auxiliary,c.spatial,c.cluster,c.secondary,c.primary};
    switch(op){
    case 0:A::auxiliary(tables,c.input.address,std::uint8_t(c.input.capacity),c.input.key,catalog);break;
    case 1:A::address(tables,c.input.address,m);break;
    case 2:A::spatial(tables,c.input.address,m);break;
    case 3:A::cluster(tables,c.input.address,m);break;
    case 4:A::secondary(tables,c.input.address,std::uint8_t(c.input.capacity),m);break;
    case 5:A::primary(tables,c.input.address,std::uint8_t(c.input.capacity),c.input.key,catalog);break;
    case 6:A::dispatch(tables,c.input.address,std::uint64_t(c.input.key)|(std::uint64_t(c.input.capacity)<<32),catalog);break;
    default:std::abort();
    }
    c.output();off=0;for(auto& f:c.fields){std::memcpy(packet+off,f.value,f.size);off+=f.size;}context=nullptr;return c.count;
}
