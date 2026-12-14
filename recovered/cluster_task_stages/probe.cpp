#include "cluster_task_stages.hpp"
#include <xmmintrin.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace O=neptune::object_catalog;
namespace A=neptune::classification_tables;namespace Q=neptune::cluster_task_stages;namespace M=neptune::memory;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000,R=0x50000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Inputs {std::uint32_t key,hash;std::uint64_t result;std::int32_t status;std::uint32_t capacity;std::uint64_t address;std::uint32_t fail_at,api_result;};
struct Context {
    Q::State stage{};std::uint32_t mxcsr=0x1f80;O::State s{};O::Remote remote{};neptune::frame_reads::State frame{};neptune::auxiliary_tasks::State auxiliary{};neptune::spatial_tasks::State spatial{};neptune::cluster_tasks::State cluster{};neptune::secondary_tasks::State secondary{};neptune::read_task_tables::Primary primary{};M::Batch batch{};M::System system{};Inputs input{};std::uint8_t default_option=0;
    std::array<std::uint8_t,0x181> options{};
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x100000),target=std::vector<std::uint8_t>(0x40000);
    std::vector<Field> fields;std::uint64_t* events=nullptr;std::uint32_t count=0,calls=0;unsigned heap=0xa0000;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6480,s.pool.root);F(0x2a6f00,s.pool.directory);F(0x2a6f08,s.pool.pages);F(0x2a7538,s.cache.buckets);
        F(0x28eff4,s.language);F(0x20ad5a,default_option);F(0x2a6200,options);F(0x28f038,remote.vmm);F(0x28f054,remote.pid);
        F(0x2876c8,frame.cache.generation);F(0x2a6788,frame.cache.buckets);F(0x2a6db0,auxiliary.buckets);
        F(0x2a6f88,spatial.buckets);F(0x2a7000,cluster.buckets);F(0x2a6f48,secondary.buckets);F(0x2a6e70,primary.buckets);
        F(0x2876b0,frame.time.milliseconds);F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);
        F(0x2a7108,cluster.due);F(0x2a7114,cluster.due_count);F(0x2a7118,cluster.index);F(0x2a711c,stage.end);F(0x2a7120,cluster.batch_size);F(0x2a71a8,cluster.phase);
        F(0x2a7148,stage.classifications);F(0x2a7150,stage.classification_count);F(0x2a7158,cluster.tertiary_index);F(0x2a715c,stage.classification_end);F(0x2a7160,stage.classification_batch);
        F(0x2a7168,cluster.secondary_index);F(0x2a7170,stage.addresses);F(0x2a7180,stage.references);F(0x2a7188,stage.positions);F(0x2a7190,stage.index);F(0x2a7194,stage.result_end);F(0x2a7198,stage.batch);
        F(0x2a5495,stage.no_lists);F(0x2a5496,stage.no_items);F(0x2a5497,stage.no_first_identifiers);F(0x287688,batch.scatter);F(0x287698,batch.count);
#undef F
        fields.push_back({P+0x1f0030,sizeof(mxcsr),&mxcsr});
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
        pointer(stage.classifications);pointer(stage.addresses);pointer(stage.references);pointer(stage.positions);
        pointer(cluster.due);pointer(cluster.buckets);pointer(s.pool.directory);pointer(s.pool.pages);pointer(s.cache.buckets);
        s.options=options.data();s.default_option=&default_option;
        // All pointer-bearing structures in this test arena have aligned pointer
        // slots; remote target addresses are outside this local arena.
        for(unsigned off=0;off<arena.size();off+=8){std::uint64_t v;std::memcpy(&v,arena.data()+off,8);v=local(v);std::memcpy(arena.data()+off,&v,8);}
    }
    std::size_t old_size(void* p){
        using neptune::frame_reads::load;
        for(unsigned i=0;i<8;++i){auto& n=*reinterpret_cast<Q::Node*>(arena.data()+0x30000+i*0xc8);
            if(load<void*>(n,0x50)!=p)continue;
            auto cap=load<std::uint32_t>(n,0xbc);
            const auto history=(std::size_t(cap)*13+7)&~std::size_t(7);const auto destinations=(history+std::size_t(cap)*14+7)&~std::size_t(7);
            return destinations+(cap-1)*28;
        }
        std::abort();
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
    c.event({4,c.address(old),size,c.address(out),0,0,0,0});std::memset(out,0xcd,size);if(old)std::memmove(out,old,std::min(size,c.old_size(old)));return out;
}
void fail_fast(std::uint32_t){std::abort();}
std::int32_t read(neptune::memory::Handle vmm,std::uint32_t pid,std::uint64_t addr,void* out,std::uint32_t size,std::uint32_t* done,std::uint64_t flags){
    auto& c=*context;++c.calls;auto destination=c.address(out);
    if(!(destination>=P&&destination<P+0x200000)&&!(destination>=B&&destination<B+0x2700000))destination=0;
    c.event({1,vmm,pid,addr,destination,size,flags,c.calls});
    if(c.calls==c.input.fail_at||!c.input.api_result||addr<R||addr-R+size>c.target.size())return 0;
    std::memcpy(out,c.target.data()+addr-R,size);if(done)*done=size;return static_cast<std::int32_t>(c.input.api_result);
}
std::int32_t scatter(M::Handle handle,std::uint64_t address,std::uint32_t size,void* out,std::uint32_t* done){
    auto& c=*context;c.event({3,handle,address,size,c.address(out),c.address(done),c.batch.count,0});return static_cast<std::int32_t>(c.input.api_result);
}
}
extern "C" __declspec(dllexport) void catalog_descriptor(std::uint32_t hash,std::uint64_t* out){
    const auto& d=O::descriptor(hash);Context c;
    const std::uint64_t data[]={d.kind,c.address(d.primary),c.address(d.secondary),d.color,d.payload,d.value_a,d.value_b,d.tag};std::memcpy(out,data,sizeof(data));
}
extern "C" __declspec(dllexport) std::uint32_t cluster_task_stages_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;for(auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t cluster_task_stages_probe(std::uint32_t op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;for(auto& f:c.fields){std::memcpy(f.value,packet+off,f.size);off+=f.size;}
    c.setup();context=&c;c.remote.read=read;c.remote.fail_fast=fail_fast;O::Memory m{&c,allocate,reallocate};A::Catalog catalog{c.s,c.remote,m};c.system.operations[0].prepare_read=scatter;c.system.operations[1].prepare_read=scatter;const auto csr=_mm_getcsr();_mm_setcsr(c.mxcsr);
    switch(op){
    case 0:Q::prepare(c.cluster,c.stage,{c.batch,c.system});break;
    case 1:Q::consume(c.cluster,c.stage,c.frame,catalog);break;
    default:std::abort();
    }
    _mm_setcsr(csr);c.output();off=0;for(auto& f:c.fields){std::memcpy(packet+off,f.value,f.size);off+=f.size;}context=nullptr;return c.count;
}
