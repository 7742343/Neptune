#include "read_tasks.hpp"
#include <algorithm>
namespace neptune::read_tasks {
namespace {
std::uint64_t now(const frame_reads::State& r){return static_cast<std::uint64_t>(r.time.milliseconds);}
void reset_object(ObjectTask& o){
    o.pending=o.valid=o.data_valid=o.read_stage=o.aux_ready=0;
    o.count=o.mode=0;o.reference=0;o.substate.fill(0);o.count_a=o.count_b=0;
    o.address_a=o.address_b=0;o.value=0;
}
}
std::uint8_t begin_primary(State& s){s.primary_phase.fill(0);return 1;}
std::uint8_t begin_world(State& s,frame_reads::State& r){
    if(r.world.object){s.world_phase.fill(0);return 1;}
    const auto t=now(r);
    if(t-s.world_last_reset>2000u){s.world.valid=0;s.world.values.fill(0);s.world.object=0;s.world.count=0;s.world_last_reset=t;}
    return 0;
}
std::uint8_t begin_controls(State& s,frame_reads::State& r){
    if(s.controls_root){s.controls_phase.fill(0);return 1;}
    const auto t=now(r);
    if(t-s.controls_last_reset>2000u){r.controls.address_a=r.controls.address_b=0;s.controls_last_reset=t;}
    return 0;
}
void expire_entity(State& s,frame_reads::State& r){
    const auto t=now(r);
    if(t-s.entity.last_reset>2000u){s.entity.last_reset=t;++s.entity.generation;r.entity.object=r.status.object=r.entity.guard=r.status.guard=0;}
}
std::uint8_t begin_entity(State& s,frame_reads::State& r){
    if(s.entity.root){++s.entity.generation;s.entity.phase.fill(0);return 1;}
    expire_entity(s,r);return 0;
}
std::uint8_t begin_object(State& s,frame_reads::State& r){
    auto& o=s.object;
    if(!o.object||o.blocked){reset_object(o);return 0;}
    if(o.previous!=o.object){o.previous=o.object;reset_object(o);}
    o.snapshot.fill(r.chains.available);o.completed=0;
    o.active_mode=o.address_b&&o.mode_selector==7;return 1;
}
void expire_selected(State& s,frame_reads::State& r){
    auto& a=s.selected;const auto t=now(r);
    if(t-a.last_reset[0]>2000u){++a.generation_a;a.invalid_a.fill(1);a.ready=0;a.last_reset[0]=t;}
    if(t-a.last_reset[1]>2000u){++a.generation_b;a.invalid_b.fill(1);a.last_reset[1]=t;}
    if(t-a.last_reset[2]>2000u){a.result=0;a.values.fill(0);a.last_reset[2]=t;}
}
std::uint8_t begin_selected(State& s,frame_reads::State& r){
    auto& a=s.selected;
    if(r.selection.actor){
        a.object=business::field<std::uint64_t>(*r.selection.actor,8);
        if(a.object){++a.generation_a;++a.generation_b;a.phase=0;a.pending=0;return 1;}
    }
    expire_selected(s,r);return 0;
}
std::uint8_t begin_split(State& s){
    auto& a=s.split;a.available=a.root!=0;
    if(a.root){
        a.requests=0;
        if(!a.phase){++a.generation;a.batch_size=static_cast<std::uint32_t>(std::max(2,a.count/10));}
        else a.phase=0;
    }
    a.index=0;return a.available;
}
}
