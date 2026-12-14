#include "read_tasks.hpp"
#include <cstdlib>
#include <cstring>
#include <vector>
namespace P=neptune::read_tasks;
namespace R=neptune::frame_reads;
namespace {
constexpr std::uint64_t B=0x140000000,T=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    P::State s{};R::State r{};neptune::business::Actor actor{};std::uint8_t result=0;std::vector<Field> fields;
    void schema(){
#define F(a,v) fields.push_back({B+(a),sizeof(v),&(v)})
        F(0x2876b0,r.time.milliseconds);F(0x2a6488,r.world.object);F(0x2a5368,r.controls.address_a);F(0x2a5370,r.controls.address_b);
        F(0x2a64d8,r.entity.object);F(0x2a64e0,r.entity.guard);F(0x2a64e8,r.status.object);F(0x2a64f0,r.status.guard);
        F(0x2a6fe0,r.selection.actor);F(0x2a5d0f,r.chains.available);
        F(0x2a52ec,s.primary_phase);F(0x2a52ee,s.world_phase);F(0x2a52fc,s.controls_phase);
        F(0x2a75e0,s.world_last_reset);F(0x2a75e8,s.controls_last_reset);F(0x2a64d0,s.controls_root);
        F(0x2a49c1,s.world.valid);F(0x2a4a08,s.world.object);F(0x2a4a20,s.world.values);F(0x2a4a60,s.world.count);
        F(0x2a64c8,s.entity.root);F(0x2a5410,s.entity.generation);F(0x2a5385,s.entity.phase);F(0x2a75f0,s.entity.last_reset);
        F(0x2a5338,s.object.object);F(0x2a7938,s.object.previous);F(0x20ad40,s.object.blocked);
        F(0x2a53b7,s.object.pending);F(0x2a5414,s.object.valid);F(0x2a5494,s.object.data_valid);
        F(0x2a5387,s.object.read_stage);F(0x2a5487,s.object.aux_ready);F(0x2a5ca4,s.object.count);
        F(0x2a5420,s.object.mode);F(0x2a7100,s.object.reference);F(0x2a5394,s.object.substate);
        F(0x2a5424,s.object.count_a);F(0x2a5428,s.object.count_b);F(0x2a5430,s.object.address_a);F(0x2a5438,s.object.address_b);
        F(0x2a5440,s.object.value);F(0x2a5444,s.object.mode_selector);F(0x2a53b4,s.object.snapshot);
        F(0x2a5397,s.object.completed);F(0x2a53b6,s.object.active_mode);
        F(0x2a6948,s.selected.object);F(0x2a5d88,s.selected.generation_a);F(0x2a6bc4,s.selected.generation_b);
        F(0x2a6bc8,s.selected.phase);F(0x2a5474,s.selected.pending);F(0x2a545f,s.selected.ready);
        F(0x2a6b00,s.selected.invalid_a);F(0x2a6b60,s.selected.invalid_b);F(0x2a6b70,s.selected.result);
        F(0x2a6b78,s.selected.values);F(0x2a7600,s.selected.last_reset);
        F(0x2a6498,s.split.root);F(0x2a5498,s.split.available);F(0x2a71ac,s.split.phase);
        F(0x2a71b0,s.split.generation);F(0x2a71b4,s.split.batch_size);F(0x2a71e4,s.split.count);
        F(0x2a71e8,s.split.index);F(0x2a7220,s.split.requests);
#undef F
        fields.push_back({T,sizeof(result),&result});fields.push_back({T+0x100,sizeof(actor),&actor});
    }
};
}
extern "C" __declspec(dllexport) std::uint32_t read_tasks_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) void read_tasks_probe(std::uint32_t op,std::uint8_t* bytes){
    Context c;c.schema();std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+off,f.size);off+=f.size;}
    auto* saved=c.r.selection.actor;c.r.selection.actor=saved?&c.actor:nullptr;
    switch(op){
        case 0:c.result=P::begin_primary(c.s);break;
        case 1:c.result=P::begin_world(c.s,c.r);break;
        case 2:c.result=P::begin_controls(c.s,c.r);break;
        case 3:c.result=P::begin_entity(c.s,c.r);break;
        case 4:c.result=P::begin_object(c.s,c.r);break;
        case 5:c.result=P::begin_selected(c.s,c.r);break;
        case 6:c.result=P::begin_split(c.s);break;
        case 7:P::expire_entity(c.s,c.r);break;
        case 8:P::expire_selected(c.s,c.r);break;
        default:std::abort();
    }
    c.r.selection.actor=saved;
    off=0;for(const auto& f:c.fields){std::memcpy(bytes+off,f.value,f.size);off+=f.size;}
}
