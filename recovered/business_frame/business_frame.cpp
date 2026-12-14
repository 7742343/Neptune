#include "business_frame.hpp"
#include <cstring>
#include <new>

namespace neptune::business {
namespace {
std::int64_t elapsed(std::int64_t now,std::int64_t before) {
    const auto bits=static_cast<std::uint64_t>(now)-static_cast<std::uint64_t>(before);
    std::int64_t value;std::memcpy(&value,&bits,sizeof(value));return value;
}
}
void reset(ActorTable& table,const font::RasterMemory& memory) {
    if(!table.buckets) {
        table.buckets=::new(memory.allocate(memory.user,0x22a00)) Actor[64];
        std::memset(table.buckets,0,0x22a00);
    } else {
        for(unsigned i=0;i<64;++i) {
            auto* actor=table.buckets+i;
            do {actor->active=0;actor=actor->next;} while(actor);
        }
    }
}
void visit(ActorTable& table,const Visitor& callback) {
    for(unsigned i=0;i<64;++i) {
        auto* actor=table.buckets+i;
        do {if(actor->active)callback.visit(callback.user,*actor);actor=actor->next;} while(actor);
    }
}
void visit_until(ActorTable& table,const Predicate& callback) {
    for(unsigned i=0;i<64;++i) {
        auto* actor=table.buckets+i;
        do {
            if(actor->active&&callback.visit(callback.user,*actor))return;
            actor=actor->next;
        } while(actor);
    }
}
void schedule(ReadSchedule& s,std::int64_t now,const ReadTasks& tasks) {
    auto write=s.write_position;
    for(std::uint8_t i=0;i<14;++i) {
        if(s.pending[i]==0&&elapsed(now,s.requested_at[i])>read_periods[i]) {
            s.pending[i]=1;s.requested_at[i]=now;
            s.queue[static_cast<std::uint32_t>(write)&15]=i;++write;
        }
    }
    s.write_position=write;
    if(s.current!=15)return;
    while(s.read_position!=s.write_position) {
        const auto i=s.queue[static_cast<std::uint32_t>(s.read_position)&15];
        ++s.read_position;
        if(tasks.begin[i](tasks.user)) {s.current=i;return;}
        s.pending[i]=0;s.requested_at[i]=0;
    }
}
void begin(FrameEntry& s,draw::Frames& frames,const EntryApi& api) {begin(FrameEntryView{s},frames,api);}
void begin(FrameEntryView s,draw::Frames& frames,const EntryApi& api) {
    api.refresh(api.user,0x2001100000000000ULL);
    if(elapsed(s.now,s.last_refresh)>667) {
        api.refresh(api.user,0x2001000400000000ULL);s.last_refresh=s.now;
    }
    draw::acquire(frames);draw::set_enabled(frames,s.suppress_draw==0);
    auto* actor=s.selected;
    if(s.block_a||s.block_b||!actor||field<std::uint8_t>(*actor,0x9c)||
       !field<std::uint8_t>(*actor,0x19f)) {
        s.ready=0;s.pending=0;s.requested_at=0;
    } else if(!field<std::uint8_t>(*actor,0x19e)&&!s.pending&&
              (elapsed(s.now,s.requested_at)>5000||
               field<std::uint64_t>(*actor,0x178)!=s.previous_object)) {
        s.requested_object=field<std::uint64_t>(*actor,0x178);
        s.metadata=api.lookup(api.user,field<std::uint32_t>(*actor,0x198));
        actor=s.selected; // Original reload after the name-cache producer.
        const auto category=field<std::uint8_t>(*actor,0x19c);
        s.category=category;
        s.category_readable=(category>=1&&category<=8)||category==12;
        s.category_special=0;
        if(category==5){
            std::uint32_t type;std::memcpy(&type,&s.metadata->reserved_08,4);
            s.category_special=type!=0x5ac7dc38;
        }
        s.category_alternate=category==6||category==12;
        s.request_phase=0;s.request_valid=1;s.pending=1;s.requested_at=s.now;
    }
    auto identity=std::uint32_t(0);
    if(actor&&!s.identity_block_a&&!s.identity_block_b)identity=field<std::uint32_t>(*actor,0x58);
    s.selected_identity=identity?identity:0x7ffffffe;
    s.ready_snapshot=s.ready;
}
}
