#include "primary_task_reset.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace P=neptune::primary_task_reset;
namespace N=neptune;
namespace {
constexpr std::uint64_t B=0x140000000,A=0x7e000000000;
constexpr unsigned ARENA=0x180000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;bool pointer;};
struct Input {std::uint64_t address,value;std::uint32_t event,size;std::uint64_t handle;};
struct Table {unsigned base,count,stride,link,attached;};
constexpr Table tables[]={
    {0,4096,0x20,0x18,0},{0x21000,16,0x18,0x10,0},
    {0x22000,32,0x90,0x88,0x78},{0x24000,64,0x48,0x40,0},
    {0x26000,256,0xc8,0xc0,0x50},{0x33000,2048,0x30,0x28,0},
    {0x4c000,128,0x20,0x18,0},{0x4e000,256,0xb0,0xa8,0},
    {0x5a000,64,0x80,0x78,0},{0x5d000,128,0x1a0,0x198,0},
    {0x6b000,128,0x18,0x10,0},{0x6c000,256,0x18,0x10,0},
    {0x6e000,64,0x160,0x158,0},{0x74000,128,0x20,0x18,0}
};
struct Context {
    N::read_tasks::State tasks{};N::frame_reads::State frame{};
    N::split_task_stages::State split{};N::secondary_tasks::State secondary{};
    N::spatial_tasks::State spatial{};N::cluster_tasks::State cluster{};
    N::reference_tasks::State reference{};N::remaining_task_stages::SelectedState selected{};
    N::auxiliary_tasks::State auxiliary{};N::identity_task_advance::State identity{};
    N::object_task_reset::State identity_reset{};N::read_task_tables::Primary primary{};
    N::entity_task_stages::State entity{};N::remaining_task_stages::PrimaryState primary_stage{};
    N::object_task_stages::State object_stage{};N::object_task_stages::Bounds defaults{};
    P::TrackedCounts counts{};Input input{};std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(ARENA);
    std::vector<Field> fields;std::uint64_t* events=nullptr;unsigned event_words=0,memory_calls=0,cursor=0x80000;
    P::Owners owners(){return {tasks,frame,split,secondary,spatial,cluster,reference,selected,auxiliary,identity,identity_reset,primary,entity,primary_stage,object_stage,defaults};}
    void schema(){
#define F(a,v) fields.push_back({B+(a),static_cast<std::uint32_t>(sizeof(v)),&(v),false})
#define PTR(a,v) fields.push_back({B+(a),static_cast<std::uint32_t>(sizeof(v)),&(v),true})
        PTR(0x2a7218,split.cache);PTR(0x2a6788,frame.cache.buckets);F(0x2876c8,frame.cache.generation);
        F(0x2a6f3c,frame.secondary_count);F(0x2a6f40,secondary.reference_count);PTR(0x2a6f48,secondary.buckets);
        F(0x2a6f80,spatial.all_count);PTR(0x2a6f88,spatial.buckets);
        F(0x2a6ff8,cluster.all_count);F(0x2a6ffc,cluster.reference_count);PTR(0x2a7000,cluster.buckets);
        F(0x2a6eb4,reference.alive);PTR(0x2a6f10,reference.buckets);
        F(0x2a5d88,tasks.selected.generation_a);F(0x2a69c0,selected.equipment_slots);
        F(0x2a6bc4,tasks.selected.generation_b);PTR(0x2a6d88,selected.cache);
        F(0x2a6d98,auxiliary.selected);PTR(0x2a6db0,auxiliary.buckets);PTR(0x2a70f8,identity.tracked);
        F(0x2a6e68,frame.primary_count);PTR(0x2a6e70,primary.buckets);
        F(0x2a5410,tasks.entity.generation);PTR(0x2a5418,entity.cache);
        F(0x2a5d40,frame.chains.roots);F(0x2a5d60,frame.chains.extra_root);F(0x2a5d3c,frame.chains.source_identity);
        F(0x2a5d68,frame.chains.extra_count);F(0x291b97,frame.chains.blocked);
        PTR(0x2a5d80,identity_reset.large);PTR(0x2a5d78,identity_reset.first);PTR(0x2a5d70,identity_reset.second);
        F(0x2a5416,identity_reset.flags);F(0x2a5f30,identity_reset.current);F(0x2a5415,identity_reset.available);
        F(0x2a5486,identity_reset.auxiliary_ready);F(0x2a70f0,identity_reset.auxiliary);
        PTR(0x2a5cd8,identity_reset.text);F(0x2a5ce4,identity_reset.text_capacity);
        F(0x2a5ce0,identity_reset.text_length);F(0x2a5cd4,identity_reset.text_state);F(0x2a5444,tasks.object.mode_selector);
        F(0x2a5d08,identity_reset.generation);F(0x2a542c,identity_reset.phase);F(0x2a75f8,identity_reset.last_reset);
        F(0x20ad44,identity_reset.marker_a);F(0x20ad48,identity_reset.marker_b);
        F(0x2876d0,primary_stage.previous_scalars);F(0x2a6488,frame.world.object);
        F(0x2a52f0,primary_stage.previous_names);F(0x2a52f8,primary_stage.previous_name_count);
        F(0x2a5338,tasks.object.object);F(0x2a64a0,primary_stage.previous_instance);F(0x2a64a8,frame.detail.object);
        F(0x2a6490,primary_stage.previous_root);F(0x2a6498,tasks.split.root);F(0x2a5358,primary_stage.previous_identifier);
        PTR(0x2a7570,object_stage.bounds);F(0x2a7540,defaults);F(0x2a64b8,frame.camera.object);
        F(0x2a64c8,tasks.entity.root);F(0x2a64d0,tasks.controls_root);F(0x20ad40,tasks.object.blocked);
        // Nearby untouched producer state guards: these are not reset by 5437C.
        F(0x2a52e0,primary_stage.names);F(0x2a52e8,primary_stage.name_count);F(0x2a52ec,tasks.primary_phase);
        F(0x2a5300,primary_stage.instance);F(0x2a5308,primary_stage.level);F(0x2a5310,primary_stage.scalars);
        F(0x2a5318,primary_stage.camera);F(0x2a5320,primary_stage.entity);F(0x2a5328,primary_stage.controls);F(0x2a5330,primary_stage.world);
        F(0x2a5340,primary_stage.object);F(0x2a5348,primary_stage.root);F(0x2a5350,primary_stage.list);F(0x2a535c,primary_stage.identifier);
        F(0x2a6b00,tasks.selected.invalid_a);F(0x2a6b60,tasks.selected.invalid_b);F(0x2a6b70,tasks.selected.result);
        F(0x2a6b78,tasks.selected.values);F(0x2a7600,tasks.selected.last_reset);F(0x2a6bc8,tasks.selected.phase);
        F(0x2a71b0,tasks.split.generation);F(0x2a71ac,tasks.split.phase);F(0x2a75f0,tasks.entity.last_reset);
        F(0x2a5d1c,identity.named_count);F(0x2a5d2c,identity.flagged_count);
        F(0x2d23b0,counts.active);F(0x2d23b4,counts.ready);F(0x2d23b8,counts.failed_or_backoff);
#undef PTR
#undef F
        fields.push_back({A,ARENA,arena.data(),false});fields.push_back({A+ARENA,sizeof(input),&input,false});
    }
    std::uint64_t local(std::uint64_t value){
        if(value>=A&&value<A+ARENA)return reinterpret_cast<std::uintptr_t>(arena.data()+value-A);
        if(value==B+0x2a7540)return reinterpret_cast<std::uintptr_t>(&defaults);
        return value;
    }
    std::uint64_t remote(std::uint64_t value){
        const auto base=reinterpret_cast<std::uintptr_t>(arena.data());
        if(value>=base&&value<base+ARENA)return A+value-base;
        if(value==reinterpret_cast<std::uintptr_t>(&defaults))return B+0x2a7540;
        return value;
    }
    void convert(void* address,bool incoming){
        std::uint64_t value;std::memcpy(&value,address,8);value=incoming?local(value):remote(value);std::memcpy(address,&value,8);
    }
    void pointers(bool incoming){
        for(const auto& f:fields)if(f.pointer)convert(f.value,incoming);
        for(unsigned shift:{0u,0x100000u})for(const auto& t:tables)for(unsigned i=0;i<t.count+4;++i){
            convert(arena.data()+shift+t.base+i*t.stride+t.link,incoming);
            if(t.attached)convert(arena.data()+shift+t.base+i*t.stride+t.attached,incoming);
        }
    }
    void event(std::array<std::uint64_t,8> values){
        for(auto value:values)events[event_words++]=value;
        if(values[0]!=1&&values[0]!=2)return;
        ++memory_calls;
        if(input.event!=memory_calls||!input.size)return;
        for(const auto& f:fields)if(input.address>=f.address&&input.address+input.size<=f.address+f.size){
            auto value=input.value;
            if(input.size==8&&(f.pointer||f.address==A))value=local(value);
            std::memcpy(static_cast<std::uint8_t*>(f.value)+input.address-f.address,&value,input.size);return;
        }
        std::abort();
    }
    void* allocate(std::size_t size){
        const auto offset=cursor;cursor=(cursor+static_cast<unsigned>(size)+15)&~15u;
        if(cursor>0x100000)std::abort();
        auto* memory=arena.data()+offset;std::memset(memory,0xcd,size);event({1,A+offset,size,0,0,0,0,0});return memory;
    }
};
void* allocate(void* user,std::size_t size){return static_cast<Context*>(user)->allocate(size);}
void release(void* user,void* value){auto& c=*static_cast<Context*>(user);c.event({2,c.remote(reinterpret_cast<std::uintptr_t>(value)),0,0,0,0,0,0});}
std::uintptr_t create(void* user,void* security,std::size_t stack,P::ThreadStart entry,void* argument,std::uint32_t flags,std::uint32_t* id){
    auto& c=*static_cast<Context*>(user);const auto result=static_cast<std::uintptr_t>(c.input.handle);
    c.event({3,reinterpret_cast<std::uintptr_t>(security),stack,reinterpret_cast<std::uintptr_t>(entry),reinterpret_cast<std::uintptr_t>(argument),flags,reinterpret_cast<std::uintptr_t>(id),result});return result;
}
bool close(void* user,std::uintptr_t handle){static_cast<Context*>(user)->event({4,handle,0,0,0,0,0,0});return false;}
}
extern "C" __declspec(dllexport) std::uint32_t primary_task_reset_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t offset=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=offset;offset+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t primary_task_reset_probe(std::uint32_t op,std::uint32_t original,std::uint8_t* bytes,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t offset=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+offset,f.size);offset+=f.size;}
    c.auxiliary.enabled=c.identity_reset.available;c.pointers(true);
    const P::Memory memory{&c,allocate,release};
    const P::Threads threads{&c,create,close,reinterpret_cast<P::ThreadStart>(B+0x73cf8)};auto owners=c.owners();
    switch(op){
    case 0:P::reset_split(c.split,memory);break;
    case 1:P::reset_addresses(c.frame,memory);break;
    case 2:P::reset_secondary(c.secondary,c.frame,memory);break;
    case 3:P::reset_spatial(c.spatial,memory);break;
    case 4:P::reset_cluster(c.cluster,memory);break;
    case 5:P::reset_reference(c.reference,memory);break;
    case 6:P::reset_selected(c.selected,c.tasks,memory);break;
    case 7:if(original)P::reset_auxiliary_original(c.auxiliary,c.identity,memory,threads);else P::reset_auxiliary(c.auxiliary,c.identity,memory);break;
    case 8:N::object_task_reset::reset(c.identity_reset,c.tasks,c.frame,memory);break;
    case 9:P::reset_primary(c.primary,c.frame,memory);break;
    case 10:P::reset_entity(c.entity,c.tasks,memory);break;
    case 11:if(original)P::reset_tracked_original(c.identity,memory,threads);else P::reset_tracked(c.identity,memory);break;
    case 12:if(original)P::reset_caches_original(owners,memory,threads);else P::reset_caches(owners,memory);break;
    case 13:if(original)P::reset_original(owners,memory,threads);else P::reset(owners,memory);break;
    case 14:c.counts=P::count_tracked(c.identity);break;
    default:std::abort();
    }
    c.pointers(false);offset=0;
    for(const auto& f:c.fields){std::memcpy(bytes+offset,f.value,f.size);offset+=f.size;}
    return c.event_words;
}
