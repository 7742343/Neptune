#include "auxiliary_task_advance.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>
namespace A=neptune::auxiliary_task_advance;
namespace B=neptune::business;
namespace O=neptune::object_task_reset;
namespace R=neptune::frame_reads;
namespace {
constexpr std::uint64_t image=0x140000000,arena_base=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;};
struct Input {std::uint64_t key;std::uint32_t id,node;std::int32_t registry_result;std::uint32_t reserved;};
struct Context {
    neptune::auxiliary_tasks::State tasks{};O::State identities{};B::ActorTable actors{};R::State frame{};A::State state{};
    Input input{};std::uint8_t completed=0;std::uint64_t result=0;std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x100000);
    std::vector<Field> fields;std::uint64_t* events=nullptr;std::uint32_t count=0;std::size_t heap=0x60000;
    void schema(){
#define F(r,v) fields.push_back({image+(r),sizeof(v),&(v)})
        F(0x2a6db0,tasks.buckets);F(0x2a6e40,tasks.due);F(0x2a6e48,tasks.due_count);F(0x2a6e4c,tasks.index);F(0x2a6e64,tasks.phase);
        F(0x2a6d90,tasks.all_count);F(0x2a6d98,tasks.selected);F(0x2a6e58,tasks.all);F(0x2a6e60,tasks.all_capacity);
        F(0x2a5d80,identities.large);F(0x2a5d78,identities.first);F(0x2a5d08,identities.generation);F(0x2a6fd8,actors.buckets);
        F(0x2876b0,frame.time.milliseconds);F(0x2a5cc4,state.me_hash);F(0x2e8e74,state.scale_74);F(0x28eff1,state.diagnostic);
#undef F
        fields.push_back({arena_base,static_cast<std::uint32_t>(arena.size()),arena.data()});
        fields.push_back({arena_base+0x110000,sizeof(input),&input});fields.push_back({arena_base+0x110040,sizeof(completed),&completed});fields.push_back({arena_base+0x110048,sizeof(result),&result});
    }
    std::uint64_t local(std::uint64_t value){for(const auto& f:fields)if(value>=f.address&&value-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.data)+value-f.address);return value;}
    std::uint64_t address(const void* value){const auto p=reinterpret_cast<std::uintptr_t>(value);for(const auto& f:fields){const auto start=reinterpret_cast<std::uintptr_t>(f.data);if(p>=start&&p-start<f.size)return f.address+p-start;}return p;}
    template<class T>void pointer(T*& p){p=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(p)));}
    void setup(){
        pointer(tasks.buckets);pointer(tasks.due);pointer(tasks.all);pointer(identities.large);pointer(identities.first);pointer(actors.buckets);
        for(unsigned i=0;i<16;++i)pointer(tasks.due[i]);
        for(unsigned i=0;i<80;++i){auto* n=R::load<neptune::auxiliary_tasks::Node*>(tasks.buckets[i],0x78);pointer(n);R::store(tasks.buckets[i],0x78,n);pointer(actors.buckets[i].next);}
        for(unsigned i=0;i<144;++i){pointer(identities.large[i].next);pointer(identities.first[i].next);identities.first[i].value=local(identities.first[i].value);}
        for(unsigned i=0;i<80;++i)pointer(reinterpret_cast<neptune::auxiliary_tasks::Node**>(arena.data()+0x4000)[i]);
    }
    void output(){for(auto& f:fields)for(unsigned i=0;i+8<=f.size;i+=8){auto* p=static_cast<std::uint8_t*>(f.data)+i;std::uint64_t v;std::memcpy(&v,p,8);v=address(reinterpret_cast<void*>(v));std::memcpy(p,&v,8);}}
    void event(std::initializer_list<std::uint64_t> values){for(auto v:values)events[count++]=v;}
    void* allocate(std::size_t size){if(heap+size>arena.size())std::abort();auto* p=arena.data()+heap;heap+=(size+15)&~std::size_t(15);std::memset(p,0xcd,size);event({0,size,address(p),0,0,0,0,0});return p;}
};
void* allocate(void* user,std::size_t size){return static_cast<Context*>(user)->allocate(size);}
void* reallocate(void* user,void* old,std::size_t size){
    auto& c=*static_cast<Context*>(user);if(c.heap+size>c.arena.size())std::abort();
    auto* p=c.arena.data()+c.heap;c.heap+=(size+15)&~std::size_t(15);std::memset(p,0xcd,size);
    std::uint64_t previous;std::memcpy(&previous,c.arena.data()+0xef000,8);if(old)std::memmove(p,old,std::min(std::size_t(previous),size));
    c.event({1,c.address(old),size,c.address(p),previous,0,0,0});return p;
}
void notice(void* user,const char16_t* text,std::uint64_t address,std::uint32_t id){
    auto& c=*static_cast<Context*>(user);if(std::u16string_view(text)!=A::missing_identity_message())std::abort();c.event({3,address,id,0,0,0,0,0});
}
std::int32_t registry(void* user,neptune::recovered::RegistryArea area,const char* name,const void* data,std::uint32_t size){
    auto& c=*static_cast<Context*>(user);if(area!=neptune::recovered::RegistryArea::neptune||std::strcmp(name,"me_hash")||size!=4)std::abort();
    std::uint32_t value;std::memcpy(&value,data,4);c.event({2,0,c.address(data),size,value,0,0,0});return c.input.registry_result;
}
}
extern "C" __declspec(dllexport) unsigned auxiliary_advance_schema(std::uint64_t* out){Context c;c.schema();unsigned index=0,offset=0;for(const auto& f:c.fields){out[index++]=f.address;out[index++]=f.size;out[index++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned auxiliary_advance_probe(unsigned op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.setup();
    A::Memory memory{&c,allocate,reallocate};A::Notice publish{&c,notice};neptune::recovered::StartupEnvironment env{};env.context=&c;env.set_binary=registry;
    switch(op){
    case 0:c.result=A::advance(c.tasks,c.identities,c.actors,c.frame,c.state,c.completed,memory,publish,env);break;
    case 1:c.result=c.address(A::lookup_id(c.identities,c.input.id));break;
    case 2:c.result=c.address(A::lookup_actor(c.actors,c.input.key));break;
    case 3:A::insert_actor(c.actors,c.tasks.buckets[c.input.node],c.state.scale_74,c.frame.time.milliseconds,memory);break;
    case 4:c.result=c.address(neptune::identity_task_stages::lookup(c.identities,c.input.key));break;
    case 5:neptune::auxiliary_tasks::compact(c.tasks,c.actors,memory);break;
    default:std::abort();
    }
    c.output();offset=0;for(const auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return c.count;
}
