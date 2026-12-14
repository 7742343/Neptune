#include "task_scheduler.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <xmmintrin.h>
namespace A=neptune::task_scheduler;
namespace O=neptune::object_catalog;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000,R=0x50000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    neptune::business::ReadSchedule schedule{};neptune::read_tasks::State tasks{};
    neptune::frame_reads::State frame{};neptune::basic_task_stages::State basic{};
    neptune::entity_task_stages::State entity{};neptune::object_task_stages::State object{};
    neptune::object_task_reset::State object_cache{};neptune::split_task_stages::State split{};
    neptune::read_task_tables::Primary primary{};neptune::secondary_tasks::State secondary{};
    neptune::secondary_task_stages::State secondary_stage{};neptune::spatial_tasks::State spatial{};
    neptune::reference_tasks::State references{};O::State catalog{};O::Remote remote{};
    std::uint32_t primary_end=0,spatial_end=0;std::uint64_t split_reset=0;
    std::uint8_t result=0,retain=0,mutation=0xff,kind=0,default_option=0;
    std::uint32_t mxcsr=0x1f80,heap=0xa0000,fail_at=0,api_result=0,calls=0,event_count=0;
    std::uint64_t query=0;std::array<std::uint8_t,0x181> options{};
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x100000),target=std::vector<std::uint8_t>(0x40000);
    std::vector<Field> fields;std::vector<std::pair<void*,std::size_t>> allocations;std::uint64_t* events=nullptr;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2876b0,frame.time.milliseconds);F(0x2876c8,frame.cache.generation);
        F(0x2a5499,schedule.current);F(0x2a7238,schedule.pending);F(0x2a7250,schedule.requested_at);
        F(0x2a52ee,tasks.world_phase);F(0x2a75e0,tasks.world_last_reset);
        F(0x2a49c1,tasks.world.valid);F(0x2a4a08,tasks.world.object);F(0x2a4a20,tasks.world.values);F(0x2a4a60,tasks.world.count);
        F(0x2a4a10,basic.world.object);F(0x2a4a30,basic.world.list);F(0x2a4a40,basic.world.backup);
        F(0x2a4a50,basic.world.output);F(0x2a4a64,basic.world.count);
        F(0x2a52fc,tasks.controls_phase);F(0x2a75e8,tasks.controls_last_reset);
        F(0x2a5398,basic.controls.first);F(0x2a53a0,basic.controls.second);
        F(0x2a5368,frame.controls.address_a);F(0x2a5370,frame.controls.address_b);
        F(0x2a5385,tasks.entity.phase);F(0x2a5410,tasks.entity.generation);F(0x2a75f0,tasks.entity.last_reset);
        F(0x2a64d8,frame.entity.object);F(0x2a64e0,frame.entity.guard);F(0x2a64e8,frame.status.object);F(0x2a64f0,frame.status.guard);
        F(0x2a53b0,entity.list.count);F(0x2a53cc,entity.index);F(0x2a53d0,entity.pending);F(0x2a53e0,entity.identifiers);
        F(0x2a53e8,entity.first);F(0x2a53f0,entity.second);F(0x2a5400,entity.first_result);F(0x2a5408,entity.second_result);
        F(0x2a5384,entity.mask);F(0x2a52fe,entity.unknown);F(0x2a52ff,entity.requests);F(0x2a5418,entity.cache);
        F(0x2a5494,tasks.object.data_valid);F(0x2a5487,tasks.object.aux_ready);F(0x2a5420,tasks.object.mode);
        F(0x2a7100,tasks.object.reference);F(0x2a5394,tasks.object.substate);
        F(0x2a5424,tasks.object.count_a);F(0x2a5428,tasks.object.count_b);F(0x2a5430,tasks.object.address_a);
        F(0x2a5438,tasks.object.address_b);F(0x2a5440,tasks.object.value);F(0x2a53b4,tasks.object.snapshot);
        F(0x2a5397,tasks.object.completed);F(0x2a53b6,tasks.object.active_mode);
        F(0x2a5468,object.inner);F(0x2a5478,object.outer);F(0x2a5490,object.values.count);
        F(0x2a7570,object.bounds);F(0x2a5d80,object_cache.large);
        F(0x2a5498,tasks.split.available);F(0x2a71ac,tasks.split.phase);F(0x2a71b4,tasks.split.batch_size);
        F(0x2a71e4,tasks.split.count);F(0x2a71e8,tasks.split.index);F(0x2a7220,tasks.split.requests);
        F(0x2a71b8,split.list.address);F(0x2a71c0,split.list.count);F(0x2a71c8,split.entries);
        F(0x2a71f0,split.page_address);F(0x2a71f8,split.remaining);F(0x2a71fc,split.page_count);F(0x2a7200,split.page);
        F(0x2a7208,split.unknown_count);F(0x2a720c,split.unknown_index);F(0x2a7210,split.unknown_end);F(0x2a7618,split_reset);
        F(0x2a6e70,primary.buckets);F(0x2a6e84,primary.due_count);F(0x2a6e68,frame.primary_count);
        F(0x2a6e98,frame.primary);F(0x2a6ea0,primary.all_capacity);F(0x2a5475,primary.active);
        F(0x2a6eb0,primary.phase);F(0x2a6e88,primary.index);F(0x2a6e8c,primary_end);
        F(0x2a6f48,secondary.buckets);F(0x2a6f5c,secondary.due_count);F(0x2a6f78,secondary.all_capacity);
        F(0x2a6f40,secondary.reference_count);F(0x2a6f38,secondary.reference_generation);
        F(0x2a6f70,frame.secondary);F(0x2a6f3c,frame.secondary_count);F(0x2a6f7c,secondary.phase);
        F(0x2a6f60,secondary.index);F(0x2a5477,secondary.active);F(0x2a6f64,secondary_stage.end);
        F(0x2a6f88,spatial.buckets);F(0x2a6f9c,spatial.due_count);F(0x2a6fb0,spatial.all);F(0x2a6fb8,spatial.all_capacity);
        F(0x2a6fc0,spatial.keys);F(0x2a6fc8,spatial.key_capacity);F(0x2a6fcc,spatial.reference_generation);
        F(0x2a6f80,spatial.all_count);F(0x2a5484,spatial.active);F(0x2a6fd0,spatial.phase);F(0x2a6fa0,spatial.index);F(0x2a6fa4,spatial_end);
        F(0x2a6f10,references.buckets);F(0x2a6f20,references.due_count);F(0x2a6eb4,references.alive);
        F(0x2a5476,references.active);F(0x2a6f34,references.phase);F(0x2a6f24,references.index);F(0x2a6f28,basic.reference_end);
        F(0x2a6480,catalog.pool.root);F(0x2a6f00,catalog.pool.directory);F(0x2a6f08,catalog.pool.pages);F(0x2a7538,catalog.cache.buckets);
        F(0x28eff4,catalog.language);F(0x20ad5a,default_option);F(0x2a6200,options);F(0x28f038,remote.vmm);F(0x28f054,remote.pid);
#undef F
        fields.push_back({P,static_cast<std::uint32_t>(arena.size()),arena.data()});
        fields.push_back({P+0x110000,static_cast<std::uint32_t>(target.size()),target.data()});
#define I(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        I(0x1f0000,result);I(0x1f0001,retain);I(0x1f0008,mxcsr);I(0x1f0010,heap);I(0x1f0018,mutation);
        I(0x1f0020,query);I(0x1f0028,kind);I(0x1f0030,fail_at);I(0x1f0034,api_result);
#undef I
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
        static const auto bounds=[](){std::size_t count;const auto* list=O::texts(count);std::uint64_t lo=~std::uint64_t(0),hi=0;
            for(std::size_t i=0;i<count;++i){const auto v=reinterpret_cast<std::uintptr_t>(list[i].text);lo=std::min(lo,v);hi=std::max(hi,v);}return std::pair{lo,hi};}();
        if(value>=bounds.first&&value<=bounds.second){std::size_t count;const auto* list=O::texts(count);
            for(std::size_t i=0;i<count;++i)if(p==list[i].text)return B+list[i].rva;}
        return value;
    }
    template<class T>void pointer(T*& p){p=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(p)));}
    void setup(){
        pointer(entity.cache);pointer(object.bounds);pointer(object_cache.large);pointer(split.entries);pointer(split.page);
        pointer(primary.buckets);pointer(frame.primary);pointer(secondary.buckets);pointer(frame.secondary);
        pointer(spatial.buckets);pointer(spatial.all);pointer(spatial.keys);pointer(references.buckets);
        pointer(catalog.pool.directory);pointer(catalog.pool.pages);pointer(catalog.cache.buckets);
        catalog.options=options.data();catalog.default_option=&default_option;
        for(unsigned off=0;off<arena.size();off+=8){std::uint64_t v;std::memcpy(&v,arena.data()+off,8);v=local(v);std::memcpy(arena.data()+off,&v,8);}
        allocations={{frame.primary,std::size_t(std::max(0,primary.all_capacity))*8},
            {frame.secondary,std::size_t(std::max(0,secondary.all_capacity))*8},
            {spatial.all,std::size_t(std::max(0,spatial.all_capacity))*8},
            {spatial.keys,std::size_t(std::max(0,spatial.key_capacity))*24}};
    }
    void output(){
        for(auto& f:fields)for(unsigned off=0;off+8<=f.size;off+=8){auto* p=static_cast<std::uint8_t*>(f.value)+off;
            std::uint64_t v;std::memcpy(&v,p,8);v=address(reinterpret_cast<const void*>(v));std::memcpy(p,&v,8);}
    }
    void event(std::initializer_list<std::uint64_t> values){for(auto v:values)events[event_count++]=v;}
    void* allocate(bool resize,void* old,std::size_t size){
        if(size>arena.size()||std::size_t(heap)+size>arena.size())std::abort();
        auto* out=arena.data()+heap;heap+=static_cast<std::uint32_t>((size+15)&~std::size_t(15));
        event({resize?4u:2u,address(old),size,address(out),0,0,0,0});std::memset(out,0xcd,size);
        if(old){const auto it=std::find_if(allocations.begin(),allocations.end(),[old](const auto& v){return v.first==old;});
            if(it==allocations.end())std::abort();
            std::memmove(out,old,std::min(size,it->second));}
        allocations.emplace_back(out,size);return out;
    }
};
thread_local Context* current;
void* allocate(void* user,std::size_t size){return static_cast<Context*>(user)->allocate(false,nullptr,size);}
void* reallocate(void* user,void* old,std::size_t size){return static_cast<Context*>(user)->allocate(true,old,size);}
void fail_fast(std::uint32_t){std::abort();}
std::int32_t read(neptune::memory::Handle vmm,std::uint32_t pid,std::uint64_t addr,void* out,std::uint32_t size,std::uint32_t* done,std::uint64_t flags){
    auto& c=*current;++c.calls;auto destination=c.address(out);
    if(!(destination>=P&&destination<P+0x200000)&&!(destination>=B&&destination<B+0x2700000))destination=0;
    c.event({1,vmm,pid,addr,destination,size,flags,c.calls});
    if(c.calls==c.fail_at||!c.api_result||addr<R||addr-R+size>c.target.size())return 0;
    if(size)std::memcpy(out,c.target.data()+addr-R,size);
    if(done)*done=size;
    return static_cast<std::int32_t>(c.api_result);
}
std::uint8_t dispatch(Context& c,unsigned task,std::uint8_t* retain){
    A::Memory memory{&c,allocate,reallocate};neptune::classification_tables::Catalog catalog{c.catalog,c.remote,memory};
    switch(task){
    case 1:return A::world(c.tasks,c.basic,c.frame,retain);
    case 2:return A::controls(c.tasks,c.basic,c.frame,retain);
    case 3:return A::entity(c.tasks,c.entity,c.frame,catalog,retain);
    case 4:return A::object(c.tasks,c.object,c.object_cache,c.frame,retain);
    case 8:return A::primary(c.primary,c.primary_end,c.frame,memory,retain);
    case 9:return A::secondary(c.secondary,c.secondary_stage,c.frame,c.references,memory,retain);
    case 10:return A::spatial(c.spatial,c.spatial_end,c.references,memory,retain);
    case 12:return A::reference(c.references,c.basic,retain);
    case 13:return A::split(c.tasks,c.split,c.frame,c.split_reset,retain);
    default:std::abort();
    }
}
template<unsigned Task>std::uint8_t callback(void* user,std::uint8_t* retain){
    auto& c=*static_cast<Context*>(user);c.event({5,Task,c.mutation,0,0,0,0,0});
    // A test-only scheduling mutation wrapper, followed by the actual task body.
    if(c.mutation!=0xff)c.schedule.current=c.mutation;
    return dispatch(c,Task,retain);
}
}
extern "C" __declspec(dllexport) std::uint32_t task_scheduler_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t task_scheduler_probe(std::uint32_t op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;for(const auto& f:c.fields){std::memcpy(f.value,packet+off,f.size);off+=f.size;}
    c.setup();current=&c;c.remote.read=read;c.remote.fail_fast=fail_fast;const auto csr=_mm_getcsr();_mm_setcsr(c.mxcsr);
    if(op==0){A::Advances api{&c,{}};api.functions[1]=callback<1>;api.functions[2]=callback<2>;api.functions[3]=callback<3>;
        api.functions[4]=callback<4>;api.functions[8]=callback<8>;api.functions[9]=callback<9>;api.functions[10]=callback<10>;
        api.functions[12]=callback<12>;api.functions[13]=callback<13>;A::finish(c.schedule,api);}
    else if(op==5){A::cache_entity_kind(c.entity,c.tasks.entity.generation,c.query,c.kind,{&c,allocate,reallocate});}
    else if(op==6){A::select_object_count(c.tasks,c.object_cache,c.frame);}
    else c.result=dispatch(c,op,&c.retain);
    _mm_setcsr(csr);c.output();off=0;for(const auto& f:c.fields){std::memcpy(packet+off,f.value,f.size);off+=f.size;}
    current=nullptr;return c.event_count;
}
