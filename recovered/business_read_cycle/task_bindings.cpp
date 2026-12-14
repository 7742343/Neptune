#include "task_bindings.hpp"
#include <bit>
#include <stdexcept>
#include <utility>

namespace neptune::business_read_cycle {
namespace {
template<unsigned I>std::uint8_t begin_entry(void* user){return static_cast<TaskBindings*>(user)->begin(I);}
template<unsigned I>void prepare_entry(void* user){static_cast<TaskBindings*>(user)->prepare(I);}
template<unsigned I>void consume_entry(void* user){static_cast<TaskBindings*>(user)->consume(I);}
template<unsigned I>std::uint8_t advance_entry(void* user,std::uint8_t* retain){return static_cast<TaskBindings*>(user)->advance(I,retain);}
template<unsigned... I>TaskStages make_tables(TaskBindings& self,std::integer_sequence<unsigned,I...>){
    return {&self,{prepare_entry<I>...},{consume_entry<I>...},{&self,{begin_entry<I>...}},{&self,{advance_entry<I>...}}};
}
}
TaskBindings::TaskBindings(Cycle& cycle,TaskOwners owners,TaskEnvironment environment):cycle_(cycle),owners_(owners),environment_(environment){}
void TaskBindings::execute(){aliases();auto stage=tables();run(cycle_,stage);aliases();}
TaskStages TaskBindings::tables(){return make_tables(*this,std::make_integer_sequence<unsigned,14>{});}
void TaskBindings::aliases(){
    auto& c=cycle_;auto& s=owners_;
    if(!s.basic.world.module_source)s.basic.world.module=s.primary_stage.image_base();
    s.basic.world.diagnostic=c.consume_state.diagnostic;
    s.selected.diagnostic=c.consume_state.diagnostic;
    s.selected.language=c.peripheral_results.language;
    s.identity.diagnostic=c.consume_state.diagnostic;
    s.auxiliary_stage.diagnostic=c.consume_state.diagnostic;
    s.auxiliary_advance.diagnostic=c.consume_state.diagnostic;
    s.auxiliary_advance.scale_74=c.bones.metrics.half_height;
    s.auxiliary.enabled=c.identities.available;
    s.cluster.frame_clock=std::bit_cast<std::int64_t>(c.results.stamp);
    s.tasks.object.blocked=c.entry.block_a;
    // Compatibility only for isolated legacy task adapters. Application
    // ActorSources directly aliases these producers and must not be copied.
    if(!c.actor_state.sources){
        c.actor_state.selected_address=s.auxiliary.selected;
        c.actor_state.me_hash=s.auxiliary_advance.me_hash;
        c.actor_state.names=s.primary_stage.previous_names;
        c.actor_state.name_count=std::bit_cast<std::int32_t>(s.primary_stage.previous_name_count);
    }
}
std::uint64_t TaskBindings::decode(void* user,std::uint64_t input){return pointer_transform::evaluate(*static_cast<const pointer_transform::Program*>(user),input);}
remaining_task_stages::PointerTransform TaskBindings::transform(){return {cycle_.object.decoder_available,const_cast<pointer_transform::Program*>(&cycle_.decoder),decode};}
std::uint8_t TaskBindings::begin(unsigned task){
    aliases();auto& c=cycle_;auto& s=owners_;const auto& e=environment_;
    std::uint8_t result;
    switch(task){
    case 0:result=read_tasks::begin_primary(s.tasks);break;
    case 1:result=read_tasks::begin_world(s.tasks,c.frame);break;
    case 2:result=read_tasks::begin_controls(s.tasks,c.frame);break;
    case 3:result=read_tasks::begin_entity(s.tasks,c.frame);break;
    case 4:result=read_tasks::begin_object(s.tasks,c.frame);break;
    case 5:result=read_tasks::begin_selected(s.tasks,c.frame);break;
    case 6:result=object_task_reset::begin(c.identities,s.tasks,c.frame,e.reset_memory);break;
    case 7:result=auxiliary_tasks::begin(s.auxiliary,c.frame,c.actors,e.memory);break;
    case 8:result=read_task_tables::begin_primary(s.primary,c.frame,e.memory);break;
    case 9:result=secondary_tasks::begin(s.secondary,c.frame,s.reference,e.memory);break;
    case 10:result=spatial_tasks::begin(s.spatial,c.frame,s.reference,e.memory);break;
    case 11:result=cluster_tasks::begin(s.cluster,c.frame,s.reference,e.memory);break;
    case 12:result=reference_tasks::begin(s.reference,c.frame.cache.generation,e.memory);break;
    case 13:result=read_tasks::begin_split(s.tasks);break;
    default:throw std::out_of_range("read task index");
    }
    aliases();return result;
}
void TaskBindings::prepare(unsigned task){
    aliases();auto& c=cycle_;auto& s=owners_;const auto& e=environment_;const auto& r=c.bones.reader;
    switch(task){
    case 0:remaining_task_stages::prepare_primary(s.tasks,s.primary_stage,r);break;
    case 1:basic_task_stages::prepare_world(s.tasks,s.basic,r);break;
    case 2:basic_task_stages::prepare_controls(s.tasks,s.basic,r);break;
    case 3:entity_task_stages::prepare(s.tasks,s.entity,r);break;
    case 4:object_task_stages::prepare(s.tasks,s.object,r);break;
    case 5:remaining_task_stages::prepare_selected(s.tasks,s.selected,r,e.diagnostic);break;
    case 6:identity_task_stages::prepare(c.identities,s.tasks,s.identity,r,e.memory);break;
    case 7:remaining_task_stages::prepare_auxiliary(s.auxiliary,s.auxiliary_stage,r);break;
    case 8:remaining_task_stages::prepare_primary_objects(s.primary,s.primary_objects,r);break;
    case 9:secondary_task_stages::prepare(s.secondary,s.secondary_stage,r);break;
    case 10:remaining_task_stages::prepare_spatial(s.spatial,s.spatial_stage,r);break;
    case 11:cluster_task_stages::prepare(s.cluster,s.cluster_stage,r);break;
    case 12:basic_task_stages::prepare_reference(s.reference,s.basic,r);break;
    case 13:split_task_stages::prepare(s.tasks,s.split,r);break;
    default:throw std::out_of_range("read task index");
    }
    aliases();
}
void TaskBindings::consume(unsigned task){
    aliases();auto& c=cycle_;auto& s=owners_;const auto& e=environment_;auto decoder=transform();
    const basic_task_stages::Catalog basic{e.catalog.state,e.catalog.remote,e.catalog.memory};
    classification_tables::Tables all{c.frame,s.auxiliary,s.spatial,s.cluster,s.secondary,s.primary};
    switch(task){
    case 0:remaining_task_stages::consume_primary(s.tasks,s.primary_stage,c.frame,e.catalog,decoder);break;
    case 1:basic_task_stages::consume_world(s.tasks,s.basic,e.world_notice);break;
    case 2:basic_task_stages::consume_controls(s.tasks,s.basic,basic);break;
    case 3:entity_task_stages::consume(s.tasks,s.entity,e.memory);break;
    case 4:object_task_stages::consume(s.tasks,s.object);break;
    case 5:remaining_task_stages::consume_selected(s.tasks,s.selected,e.catalog,decoder);break;
    case 6:identity_task_stages::consume(c.identities,s.tasks,c.frame,s.identity,e.memory,e.identity_notice);break;
    case 7:remaining_task_stages::consume_auxiliary(s.auxiliary,s.auxiliary_stage,c.frame,decoder,e.diagnostic);break;
    case 8:remaining_task_stages::consume_primary_objects(s.primary,s.primary_objects,c.frame,decoder);break;
    case 9:secondary_task_stages::consume(s.secondary,s.secondary_stage,c.frame,e.memory);break;
    case 10:remaining_task_stages::consume_spatial(s.spatial,s.spatial_stage,c.frame,decoder);break;
    case 11:cluster_task_stages::consume(s.cluster,s.cluster_stage,c.frame,e.catalog);break;
    case 12:basic_task_stages::consume_reference(s.reference,s.basic,basic);break;
    case 13:split_task_stages::consume(s.tasks,s.split,all,e.catalog);break;
    default:throw std::out_of_range("read task index");
    }
    aliases();
}
std::uint8_t TaskBindings::advance(unsigned task,std::uint8_t* retain){
    aliases();auto& c=cycle_;auto& s=owners_;const auto& e=environment_;
    std::uint8_t result;
    switch(task){
    case 0:{
        primary_task_reset::Owners owner{s.tasks,c.frame,s.split,s.secondary,s.spatial,s.cluster,s.reference,s.selected,
            s.auxiliary,s.identity_advance,c.identities,s.primary,s.entity,s.primary_stage,s.object,e.default_bounds};
        // The corresponding signed/unsigned type may alias in C++. Do not
        // bit_cast a snapshot: reset allocators may update this live clock.
        const auto& now=reinterpret_cast<const std::uint64_t&>(c.frame.time.milliseconds);
        result=primary_task_advance::advance(s.primary_advance,owner,e.reset_memory,now,*retain);
        // 20AD40 was written by task0/reset; publish before aliases reloads it.
        c.entry.block_a=s.tasks.object.blocked;
        break;
    }
    case 1:result=task_scheduler::world(s.tasks,s.basic,c.frame,retain);break;
    case 2:result=task_scheduler::controls(s.tasks,s.basic,c.frame,retain);break;
    case 3:result=task_scheduler::entity(s.tasks,s.entity,c.frame,e.catalog,retain);break;
    case 4:result=task_scheduler::object(s.tasks,s.object,c.identities,c.frame,retain);break;
    case 5:result=selected_task_advance::advance(s.tasks,s.selected,s.selected_advance,c.frame,{e.catalog.state.options+0x80},e.catalog,retain);break;
    case 6:result=identity_task_advance::advance(c.identities,s.tasks,c.frame,s.identity,s.identity_advance,s.auxiliary_advance.me_hash,e.reset_memory,e.identity_advance_notice,retain);break;
    case 7:result=auxiliary_task_advance::advance(s.auxiliary,c.identities,c.actors,c.frame,s.auxiliary_advance,*retain,e.memory,e.auxiliary_notice,e.registry);break;
    case 8:result=task_scheduler::primary(s.primary,std::uint32_t(s.primary_objects.end),c.frame,e.memory,retain);break;
    case 9:result=task_scheduler::secondary(s.secondary,s.secondary_stage,c.frame,s.reference,e.memory,retain);break;
    case 10:result=task_scheduler::spatial(s.spatial,std::uint32_t(s.spatial_stage.end),s.reference,e.memory,retain);break;
    case 11:result=cluster_task_advance::advance(s.cluster,s.cluster_stage,s.cluster_advance,c.frame,s.reference,e.memory,retain);break;
    case 12:result=task_scheduler::reference(s.reference,s.basic,retain);break;
    case 13:result=task_scheduler::split(s.tasks,s.split,c.frame,s.split_last_reset,retain);break;
    default:throw std::out_of_range("read task index");
    }
    aliases();return result;
}
}
