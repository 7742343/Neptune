#include "cycle.hpp"

namespace neptune::business_read_cycle {
namespace {
void prepare_actor(void* user,Actor& actor){
    auto& c=*static_cast<Cycle*>(user);
    actor_prepare_first(actor,c.frame,c.identities,c.actor_state,c.bones.reader);
}
void consume_actor(void* user,Actor& actor){
    auto& c=*static_cast<Cycle*>(user);
    actor_consume_first(actor,c.frame,c.identities,c.consume_state,c.bones.names,c.bones.remote,c.bones.memory,c.bones.log);
}
void prepare_bones(void* user,Actor& actor){actor_prepare_second(actor,static_cast<Cycle*>(user)->bones);}
void consume_bones(void* user,Actor& actor){actor_consume_second(actor,static_cast<Cycle*>(user)->frame);}
void live_selection(Cycle& c){
    // Aliases split by the earlier independently verified modules. Refresh at
    // the actual consumers; do not retain a per-frame private selection copy.
    c.frame.selection.actor=c.entry.selected;
    c.frame.selection.blocked=c.entry.block_b;
    c.frame.controls.ready_a=c.entry.ready_snapshot;
    if(!c.frame.controls.ready_b_source)c.frame.controls.ready_b=c.object.current_results[1]; //standalone2A66C2 adapter only
    c.actor_state.selected_identity=c.entry.selected_identity;
    c.actor_state.force=c.entry.identity_block_b;
}
}
void run(Cycle& c,const TaskStages& tasks){
    auto& reader=c.bones.reader;
    auto& batch=reader.batch;
    live_selection(c);
    business::schedule(c.schedule,c.frame.time.milliseconds,tasks.begin);
    batch.count=peripheral_reads::prepare(c.peripheral,c.key_buffers,&batch.scatter,c.frame.time.fast_ticks,reader.system);
    frame_reads::world(c.frame,reader);
    frame_reads::camera(c.frame,reader);
    if(c.schedule.current!=15)tasks.prepare[c.schedule.current](tasks.user);
    frame_reads::status(c.frame,reader);
    frame_reads::entity(c.frame,reader);
    frame_reads::detail(c.frame,reader);
    live_selection(c);
    frame_reads::controls(c.frame,reader);
    frame_reads::primary(c.frame,reader);
    frame_reads::secondary(c.frame,reader);
    frame_reads::selection(c.frame,reader);
    frame_reads::chains(c.frame,reader);
    object_prepare_first(c.entry,c.object,reader);
    business::visit(c.actors,{&c,prepare_actor});
    if(batch.count){
        if(c.actor_state.write_mode_a||c.actor_state.write_mode_b)memory::execute(&batch.scatter,reader.system);
        else memory::execute_read(&batch.scatter,0,reader.system);
        memory::clear(&batch.scatter,0,0,reader.system);
        peripheral_results::consume(c.peripheral,c.peripheral_results,c.key_buffers,c.frame.time.fast_ticks,c.peripheral_api);
        frame_results::world(c.frame,c.results);
        frame_results::camera(c.frame,c.results);
        // The original reloads current after the first scatter execution.
        if(c.schedule.current!=15)tasks.consume[c.schedule.current](tasks.user);
        frame_results::status(c.frame,c.results);
        frame_results::entity(c.frame,c.results);
        frame_results::detail(c.frame,c.results);
        frame_results::controls(c.frame,c.results);
        frame_results::primary(c.frame,c.results);
        frame_results::secondary(c.frame,c.results);
        frame_results::selection(c.frame,c.results);
        frame_results::chains(c.frame,c.results);
        object_consume_first(c.entry,c.object,c.decoder);
        live_selection(c);
        business::visit(c.actors,{&c,consume_actor});
        batch.count=0;
        frame_followup::prepare_status(c.frame,c.followup,reader);
        frame_followup::prepare_entity(c.frame,c.followup,reader);
        frame_reads::chains(c.frame,reader);
        object_prepare_second(c.entry,c.object,reader);
        business::visit(c.actors,{&c,prepare_bones});
        if(batch.count){
            memory::execute_read(&batch.scatter,0,reader.system);
            memory::clear(&batch.scatter,0,0,reader.system);
            frame_followup::consume_status(c.frame,c.followup);
            frame_followup::consume_entity(c.frame,c.followup);
            frame_results::chains(c.frame,c.results);
            object_consume_second(c.entry,c.object,c.results);
            live_selection(c);
            business::visit(c.actors,{&c,consume_bones});
        }
    }
    task_scheduler::finish(c.schedule,tasks.advance);
}
}
