// Test adapters only: callback results and decoded objects are explicit inputs.
#include "business_frame.hpp"
#include <memory>
#include <vector>

namespace B=neptune::business;
namespace D=neptune::draw;
namespace {
template<class T>T get(const std::uint8_t* p,std::size_t off){T v;std::memcpy(&v,p+off,sizeof(v));return v;}
template<class T>void put(std::uint8_t* p,std::size_t off,T v){std::memcpy(p+off,&v,sizeof(v));}
struct Tasks {
    B::ReadSchedule* state;const std::uint8_t* returns;std::uint32_t mutate,count=0;
    std::uint64_t* events;
    template<unsigned I>static std::uint8_t call(void* p){
        auto& t=*static_cast<Tasks*>(p);auto& s=*t.state;
        t.events[t.count++]=I;t.events[t.count++]=s.read_position;t.events[t.count++]=s.write_position;
        if(t.mutate){s.pending[I]=0x7f;s.requested_at[I]=-777;s.current=3;}
        return t.returns[I];
    }
    B::ReadTasks api(){return {this,{call<0>,call<1>,call<2>,call<3>,call<4>,call<5>,call<6>,
                                   call<7>,call<8>,call<9>,call<10>,call<11>,call<12>,call<13>}};}
};
struct Actors {
    std::uint32_t stop,mutate,count=0;std::uint64_t* events;
    static std::uint8_t test(void* p,B::Actor& actor){
        auto& c=*static_cast<Actors*>(p);const auto id=B::field<std::uint32_t>(actor,8);
        c.events[c.count++]=id;
        if(c.mutate){actor.active=0;if(actor.next)actor.next=actor.next->next;}
        return id==c.stop?0x80:0;
    }
    static void each(void* p,B::Actor& actor){test(p,actor);}
};
struct Entry {
    B::FrameEntry* state;B::Actor* actors;neptune::object_names::Entry* metadata;
    std::uint32_t mode,count=0;std::int64_t after;std::uint64_t* events;
    static void refresh(void* p,std::uint64_t option){auto& c=*static_cast<Entry*>(p);c.events[c.count++]=1;c.events[c.count++]=option;if(c.mode&4)c.state->now=c.after;}
    static neptune::object_names::Entry* lookup(void* p,std::uint32_t key){
        auto& c=*static_cast<Entry*>(p);c.events[c.count++]=2;c.events[c.count++]=key;
        if(c.mode&1)c.state->selected=c.actors+1;
        if(c.mode&2)c.state->now=c.after;
        return c.mode&8?nullptr:c.metadata;
    }
};
}
extern "C" __declspec(dllexport) std::uint32_t schedule_probe(std::uint8_t* bytes,std::int64_t now,
    const std::uint8_t* returns,std::uint32_t mutate,std::uint64_t* events) {
    B::ReadSchedule s;
    std::memcpy(s.queue.data(),bytes,16);std::memcpy(s.pending.data(),bytes+16,14);
    std::memcpy(s.requested_at.data(),bytes+32,112);
    s.read_position=get<std::uint64_t>(bytes,144);s.write_position=get<std::uint64_t>(bytes,152);s.current=bytes[160];
    Tasks t{&s,returns,mutate,0,events};B::schedule(s,now,t.api());
    std::memcpy(bytes,s.queue.data(),16);std::memcpy(bytes+16,s.pending.data(),14);
    std::memcpy(bytes+32,s.requested_at.data(),112);
    put(bytes,144,s.read_position);put(bytes,152,s.write_position);bytes[160]=s.current;
    return t.count;
}
extern "C" __declspec(dllexport) std::uint32_t actors_probe(std::uint32_t kind,std::uint8_t* bytes,
    std::uint32_t count,std::uint32_t stop,std::uint32_t mutate,std::uint64_t* events) {
    if(kind==3) {
        B::ActorTable table;
        neptune::font::RasterMemory memory{events,[](void* p,std::size_t n)->void*{
            *static_cast<std::uint64_t*>(p)=n;return ::operator new(n);
        },nullptr,nullptr};
        B::reset(table,memory);std::memcpy(bytes,table.buckets,0x22a00);::operator delete(table.buckets);return 1;
    }
    std::vector<B::Actor> nodes(count);std::memcpy(nodes.data(),bytes,std::size_t(count)*sizeof(B::Actor));
    for(unsigned i=0;i<count;++i){const auto next=get<std::uint64_t>(bytes,i*sizeof(B::Actor)+0x8a0);nodes[i].next=next==UINT64_MAX?nullptr:nodes.data()+next;}
    B::ActorTable table{nodes.data()};Actors a{stop,mutate,0,events};
    if(kind==0)B::reset(table,{nullptr,nullptr,nullptr,nullptr});
    else if(kind==1)B::visit(table,{&a,Actors::each});
    else B::visit_until(table,{&a,Actors::test});
    for(unsigned i=0;i<count;++i){
        std::memcpy(bytes+i*sizeof(B::Actor),&nodes[i],sizeof(B::Actor));
        put(bytes,i*sizeof(B::Actor)+0x8a0,nodes[i].next?std::uint64_t(nodes[i].next-nodes.data()):UINT64_MAX);
    }
    return a.count;
}
extern "C" __declspec(dllexport) std::uint32_t entry_probe(std::uint8_t* bytes,std::uint64_t* events) {
    B::Actor actors[2]{};for(unsigned i=0;i<2;++i)std::memcpy(&actors[i],bytes+88+i*0x1a0,0x1a0);
    neptune::object_names::Entry metadata{};metadata.reserved_08=get<std::uint32_t>(bytes,68);
    B::FrameEntry s;
    s.now=get<std::int64_t>(bytes,0);s.last_refresh=get<std::int64_t>(bytes,8);
    auto flags=std::array<std::uint8_t*,14>{&s.suppress_draw,&s.block_a,&s.block_b,&s.pending,&s.ready,
        &s.request_phase,&s.request_valid,&s.identity_block_a,&s.identity_block_b,&s.ready_snapshot,
        &s.category,&s.category_readable,&s.category_special,&s.category_alternate};
    for(unsigned i=0;i<flags.size();++i)*flags[i]=bytes[16+i];
    s.requested_at=get<std::int64_t>(bytes,32);s.previous_object=get<std::uint64_t>(bytes,40);
    s.requested_object=get<std::uint64_t>(bytes,48);s.selected_identity=get<std::uint32_t>(bytes,56);
    auto selected=get<std::uint32_t>(bytes,60);s.selected=selected?actors+selected-1:nullptr;
    s.metadata=get<std::uint32_t>(bytes,64)?&metadata:nullptr;
    Entry e{&s,actors,&metadata,get<std::uint32_t>(bytes,72),0,get<std::int64_t>(bytes,80),events};
    static auto frames=std::make_unique<D::Frames>();
    for(unsigned i=0;i<3;++i){frames->frames[i].lock=get<std::uint64_t>(bytes,920+16*i);frames->frames[i].sequence=get<std::uint64_t>(bytes,928+16*i);}
    B::begin(s,*frames,{&e,Entry::refresh,Entry::lookup});
    put(bytes,0,s.now);put(bytes,8,s.last_refresh);
    for(unsigned i=0;i<flags.size();++i)bytes[16+i]=*flags[i];
    put(bytes,32,s.requested_at);put(bytes,40,s.previous_object);put(bytes,48,s.requested_object);put(bytes,56,s.selected_identity);
    put(bytes,60,s.selected?std::uint32_t(s.selected-actors+1):0u);put(bytes,64,s.metadata?1u:0u);
    put(bytes,976,std::uint32_t(frames->active-frames->frames.data()));put(bytes,980,std::uint32_t(frames->enabled));
    put(bytes,984,std::uint64_t(frames->writer.cursor-frames->active->data.data()));
    put(bytes,992,std::uint64_t(frames->writer.end-frames->active->data.data()));
    put(bytes,1000,std::uint64_t(frames->writer.advance==&frames->writer.cursor));
    for(unsigned i=0;i<3;++i){put(bytes,1008+16*i,frames->frames[i].lock.load());put(bytes,1016+16*i,frames->frames[i].sequence);}
    return e.count;
}
