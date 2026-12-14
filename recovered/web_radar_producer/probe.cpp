#include "web_radar_producer.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace N=neptune;namespace R=N::web_radar_producer;
namespace {
constexpr std::uint64_t B=0x140000000,A=0x7e000000000;
constexpr std::size_t ARENA=0x100000;
struct Field {std::uint64_t address,size;void* data;bool pointer;};
struct Input {std::uint64_t argument;std::uint32_t number,padding;std::uint64_t result;};
struct Probe {
    R::State state{};N::web_radar::State radar;N::business::ActorTable actors{};
    N::frame_reads::State frame{};N::read_tasks::State tasks{};N::object_task_stages::State object{};
    N::object_task_reset::State identities{};N::identity_task_advance::State tracked{};
    N::config::Storage config{};std::uint32_t selected=0;N::object_task_stages::Bounds defaults{};
    N::position_sharing::State sharing{};R::PeerView peers{};Input input{};
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(ARENA);
    std::vector<Field> fields;std::vector<std::pair<std::uint64_t,std::size_t>> allocations;
    std::uint64_t* events=nullptr;std::uint32_t event_words=0;std::size_t cursor=0x80000;
    R::Context context(){return {state,radar,actors,frame,tasks,object,identities,tracked,config,selected,defaults,sharing,peers};}
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v),false})
#define P(r,v) fields.push_back({B+(r),sizeof(v),&(v),true})
        F(0x2d2388,state.last);P(0x2d2390,state.current);F(0x2d2398,state.scale);
        fields.push_back({B+0x2a5d0f,1,const_cast<std::uint8_t*>(&radar.connected),false});
        F(0x2a7360,radar.frames);F(0x2876b0,frame.time.milliseconds);P(0x2a6fd8,actors.buckets);
        F(0x20ad40,tasks.object.blocked);F(0x2a53b7,tasks.object.pending);F(0x2a5ca4,tasks.object.count);
        F(0x2a54a0,object.retained);P(0x2a7570,object.bounds);F(0x2a7540,defaults);
        F(0x2a5468,object.inner);F(0x2a5478,object.outer);
        F(0x2a6e68,frame.primary_count);P(0x2a6e98,frame.primary);
        F(0x2a6f3c,frame.secondary_count);P(0x2a6f70,frame.secondary);
        F(0x2a67a0,frame.chains.result);F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);
        P(0x2a5d80,identities.large);P(0x2a5d78,identities.first);P(0x2a5d70,identities.second);F(0x2a5f30,identities.current);F(0x2a5d08,identities.generation);
        P(0x2a70f8,tracked.tracked);F(0x2a60e0,config.values);F(0x2a7980,selected);
        F(0x296840,sharing);F(0x2c1710,peers.points);F(0x2c1df0,peers.count);
#undef P
#undef F
        fields.push_back({A,ARENA,arena.data(),false});fields.push_back({A+ARENA,sizeof(input),&input,false});
    }
    std::uint64_t local(std::uint64_t p){
        if(A<=p&&p<A+ARENA)return reinterpret_cast<std::uintptr_t>(arena.data()+p-A);
        for(const auto& f:fields)if(B<=f.address&&f.address<=p&&p<f.address+f.size)return reinterpret_cast<std::uintptr_t>(f.data)+p-f.address;
        return p;
    }
    std::uint64_t remote(std::uint64_t p){
        for(const auto& f:fields){const auto start=reinterpret_cast<std::uintptr_t>(f.data);if(start<=p&&p<start+f.size)return f.address+p-start;}
        return p;
    }
    void convert(void* memory,bool incoming){std::uint64_t p;std::memcpy(&p,memory,8);p=incoming?local(p):remote(p);std::memcpy(memory,&p,8);}
    void pointers(bool incoming){
        for(const auto& f:fields)if(f.pointer)convert(f.data,incoming);
        for(auto& f:radar.frames)convert(&f.data,incoming);
        for(unsigned i=0;i<64;++i)convert(arena.data()+i*0x8a8+0x8a0,incoming);
        convert(arena.data()+0x47000+0x8a0,incoming);
        for(unsigned i=0;i<128;++i)convert(arena.data()+0x23000+i*0x1a0+0x198,incoming);
        convert(arena.data()+0x49000+0x198,incoming);
        for(unsigned i=0;i<128;++i){convert(arena.data()+0x30000+i*24+8,incoming);convert(arena.data()+0x30000+i*24+16,incoming);}
        for(unsigned i=0;i<256;++i){convert(arena.data()+0x31000+i*24+8,incoming);convert(arena.data()+0x31000+i*24+16,incoming);convert(arena.data()+0x33000+i*0xb0+0xa8,incoming);}
        convert(arena.data()+0x49200+8,incoming);convert(arena.data()+0x49200+16,incoming);convert(arena.data()+0x49300+0xa8,incoming);
        for(unsigned i=0;i<32;++i){convert(arena.data()+0x40000+i*8,incoming);convert(arena.data()+0x44000+i*8,incoming);}
        convert(arena.data()+0x48000+0x20,incoming);convert(&identities.current.next,incoming);
    }
    void* resize(void* old,std::size_t size){
        const auto before=remote(reinterpret_cast<std::uintptr_t>(old));const auto found=std::find_if(allocations.begin(),allocations.end(),[&](auto row){return row.first==before;});if(found==allocations.end())std::abort();
        const auto offset=cursor;cursor=(cursor+size+15)&~std::size_t(15);if(cursor>ARENA)std::abort();
        void* next=arena.data()+offset;std::memcpy(next,old,std::min(found->second,size));allocations.push_back({A+offset,size});
        events[event_words++]=before;events[event_words++]=size;events[event_words++]=A+offset;return next;
    }
};
void* resize(void* user,void* old,std::size_t size){return static_cast<Probe*>(user)->resize(old,size);}
}
extern "C" __declspec(dllexport) std::uint32_t radar_producer_schema(std::uint64_t* out){Probe p;p.schema();std::uint64_t offset=0;for(const auto& f:p.fields){*out++=f.address;*out++=f.size;*out++=offset;offset+=f.size;}return static_cast<std::uint32_t>(p.fields.size());}
extern "C" __declspec(dllexport) std::uint32_t radar_producer_probe(std::uint32_t mode,void* packet,std::uint64_t* events){
    Probe p;p.schema();p.events=events;auto* bytes=static_cast<std::uint8_t*>(packet);std::size_t offset=0;
    for(auto& f:p.fields){std::memcpy(f.data,bytes+offset,f.size);offset+=f.size;}
    for(const auto& f:p.radar.frames)p.allocations.push_back({reinterpret_cast<std::uintptr_t>(f.data),static_cast<std::size_t>(f.capacity)});
    p.pointers(true);auto c=p.context();const R::Memory memory{&p,resize};
    auto* actor=reinterpret_cast<N::business::Actor*>(p.local(p.input.argument));
    switch(mode){
    case 0:R::publish(c,memory);break;
    case 1:R::emit_actor(c,*actor,memory);break;
    case 2:p.input.result=static_cast<std::uint32_t>(R::mapped_team(c,std::bit_cast<std::int32_t>(p.input.number)));break;
    case 3:p.input.result=R::palette_color(std::bit_cast<std::int32_t>(p.input.number));break;
    case 4:p.input.result=R::actor_color(c,*actor);break;
    case 5:p.input.result=p.remote(reinterpret_cast<std::uintptr_t>(R::find_tracked(c,p.input.number)));break;
    default:std::abort();
    }
    p.pointers(false);offset=0;for(const auto& f:p.fields){std::memcpy(bytes+offset,f.data,f.size);offset+=f.size;}
    return p.event_words;
}
