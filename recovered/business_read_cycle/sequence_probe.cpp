// Private test adapter: every called function is an explicit recorded boundary.
// Do not link this file into the recovered native module or the application.
#include "cycle.hpp"
#include <utility>
namespace Q=neptune::business_read_cycle;
namespace {
struct Input {
    std::uint32_t initial_count,peripheral_count,first_count,second_count;
    std::uint8_t current,consume_current,mode_a,mode_b;
    std::uint32_t mutate;
};
static_assert(sizeof(Input)==24);
struct Fixture {
    Input input;
    std::uint64_t* events;
    unsigned count=0,executions=0;
    neptune::business::ReadSchedule schedule{};
    neptune::memory::Batch batch{};
    Q::ActorState actor{};
};
thread_local Fixture* fixture;
void event(std::uint32_t id,std::uint64_t arg0=0,std::uint64_t arg1=0){
    auto& f=*fixture;
    const std::uint64_t row[]={id,f.batch.count,f.schedule.current,std::uint32_t(f.actor.write_mode_a)|(std::uint32_t(f.actor.write_mode_b)<<8),arg0,arg1};
    for(auto v:row)f.events[f.count++]=v;
    if(id==0x5164c){f.batch.count+=42;f.schedule.current=f.input.current;}
    if(id==0x748d8)f.batch.count+=f.input.first_count;
    if(id==0x697a4)f.batch.count+=f.input.second_count;
    if(id==0x32fb8&&(f.input.mutate&1)){f.actor.write_mode_a^=1;f.actor.write_mode_b^=1;}
    if(id>=0x100000&&id<0x10000e&&(f.input.mutate&2))f.schedule.current=15;
    if((id==0xe784c||id==0xe77fc)&&f.executions++==0&&f.input.consume_current!=255)f.schedule.current=f.input.consume_current;
    if(id>=0x110000&&id<0x11000e&&(f.input.mutate&4))f.schedule.current=15;
    if(id==0x4c570)f.schedule.current=15;
}
template<unsigned I>void prepare(void*){event(0x100000+I);}
template<unsigned I>void consume(void*){event(0x110000+I);}
template<unsigned I>std::uint8_t begin(void*){event(0x120000+I);return 0;}
template<unsigned I>std::uint8_t advance(void*,std::uint8_t*){event(0x130000+I);return 0;}
template<unsigned... I>Q::TaskStages stages(std::integer_sequence<unsigned,I...>){return {nullptr,{prepare<I>...},{consume<I>...},{nullptr,{begin<I>...}},{nullptr,{advance<I>...}}};}
}
namespace neptune::business {
void schedule(ReadSchedule&,std::int64_t now,const ReadTasks&){event(0x5164c,std::uint64_t(now));}
void visit(ActorTable&,const Visitor& callback){event(0x72c84);Actor actor{};callback.visit(callback.user,actor);}
}
namespace neptune::peripheral_reads {
std::uint32_t prepare(State&,Buffers,memory::Scatter*,std::int64_t now,const memory::System&){event(0xe963c,std::uint64_t(now));return fixture->input.peripheral_count;}
}
namespace neptune::peripheral_results {
void consume(peripheral_reads::State&,State&,peripheral_reads::Buffers,std::int64_t now,const Api&){event(0xe9840,std::uint64_t(now));}
}
namespace neptune::task_scheduler {
void finish(business::ReadSchedule&,const Advances&){event(0x4c570);}
}
namespace neptune::memory {
std::int32_t execute(Scatter*,const System&){event(0xe77fc);return 0;}
std::int32_t execute_read(Scatter*,std::uint32_t flags,const System&){event(0xe784c,flags);return 0;}
std::int32_t clear(Scatter*,std::uint32_t pid,std::uint32_t flags,const System&){event(0xe76e4,pid,flags);return 0;}
}
namespace neptune::frame_reads {
#define PREP(name,rva) void name(State&,const Reader&){event(rva);}
PREP(world,0x748d8) PREP(camera,0x48458) PREP(status,0x696cc) PREP(entity,0x69524)
PREP(detail,0x6a410) PREP(controls,0x744cc) PREP(primary,0x49c40) PREP(secondary,0x49948)
PREP(selection,0x49b2c) PREP(chains,0x4a0d8)
#undef PREP
}
namespace neptune::frame_results {
#define CONSUME(name,rva) void name(State&,Outputs&){event(rva);}
CONSUME(world,0x7497c) CONSUME(camera,0x48548) CONSUME(status,0x69864) CONSUME(entity,0x6963c)
CONSUME(detail,0x6a4d0) CONSUME(controls,0x74568) CONSUME(primary,0x49e94) CONSUME(secondary,0x499c4)
CONSUME(selection,0x49be0) CONSUME(chains,0x4a468)
#undef CONSUME
}
namespace neptune::frame_followup {
void prepare_status(frame_reads::State&,State&,const frame_reads::Reader&){event(0x697a4);}
void prepare_entity(frame_reads::State&,State&,const frame_reads::Reader&){event(0x695f4);}
void consume_status(frame_reads::State&,State&){event(0x69890);}
void consume_entity(frame_reads::State&,State&){event(0x6967c);}
}
namespace neptune::business_read_cycle {
void object_prepare_first(business::FrameEntryView,ObjectState&,const frame_reads::Reader&){event(0x54ce1);}
void object_consume_first(business::FrameEntryView,ObjectState&,const pointer_transform::Program&){event(0x55130);}
void object_prepare_second(business::FrameEntryView,ObjectState&,const frame_reads::Reader&){event(0x554b9);}
void object_consume_second(business::FrameEntryView,ObjectState&,const frame_results::Outputs&){event(0x55695);}
void actor_prepare_first(Actor&,frame_reads::State&,object_task_reset::State&,ActorState&,const frame_reads::Reader&){event(0x32fb8);}
void actor_consume_first(Actor&,frame_reads::State&,object_task_reset::State&,ConsumeState&,object_catalog::Pool&,const object_catalog::Remote&,const object_catalog::Memory&,const Log&){event(0x3332c);}
void actor_prepare_second(Actor&,BoneContext&){event(0x3362c);}
void actor_consume_second(Actor&,frame_reads::State&){event(0x338bc);}
}
extern "C" __declspec(dllexport) std::uint32_t cycle_sequence(const Input* input,std::uint64_t* events,std::uint64_t* result){
    Fixture f{*input,events};fixture=&f;f.batch.count=input->initial_count;f.schedule.current=15;f.actor.write_mode_a=input->mode_a;f.actor.write_mode_b=input->mode_b;
    neptune::business::FrameEntry entry{};neptune::business::ActorTable actors{};
    Q::ObjectState object{};Q::ConsumeState consume{};neptune::object_task_reset::State ids{};
    neptune::frame_reads::State frame{};frame.time.milliseconds=123;frame.time.fast_ticks=456;
    neptune::frame_results::Outputs outputs{};neptune::frame_followup::State followup{};
    neptune::peripheral_reads::State peripheral{};neptune::peripheral_results::State per_result{};neptune::peripheral_results::Api per_api{};
    neptune::memory::System system{};neptune::frame_reads::Reader reader{f.batch,system};
    Q::BoneState bones{};Q::ProjectionState projection{};neptune::render_metrics::State metrics{};
    neptune::object_catalog::Pool names{};neptune::object_catalog::Remote remote{};neptune::object_catalog::Memory memory{};
    Q::Log log{};neptune::draw::Writer writer{};neptune::pointer_transform::Program decoder{};
    Q::BoneContext bc{frame,object,consume,bones,projection,outputs,metrics,names,remote,memory,nullptr,log,writer,reader};
    Q::Cycle cycle{f.schedule,entry,actors,object,f.actor,consume,ids,frame,outputs,followup,peripheral,per_result,neptune::peripheral_reads::buffers(peripheral),per_api,decoder,bc};
    auto tables=stages(std::make_integer_sequence<unsigned,14>{});Q::run(cycle,tables);
    result[0]=f.batch.count;result[1]=f.schedule.current;result[2]=f.actor.write_mode_a;result[3]=f.actor.write_mode_b;fixture=nullptr;return f.count;
}
