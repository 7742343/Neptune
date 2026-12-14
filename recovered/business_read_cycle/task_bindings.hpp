#pragma once
#include "cycle.hpp"
#include "../primary_task_advance/primary_task_advance.hpp"
#include "../remaining_task_stages/primary_object_stages.hpp"
#include "../secondary_task_stages/secondary_task_stages.hpp"
#include "../cluster_task_advance/cluster_task_advance.hpp"
#include "../selected_task_advance/selected_task_advance.hpp"

namespace neptune::business_read_cycle {
struct TaskOwners {
    read_tasks::State& tasks;
    basic_task_stages::State& basic;
    remaining_task_stages::PrimaryState& primary_stage;
    primary_task_advance::State& primary_advance;
    entity_task_stages::State& entity;
    object_task_stages::StateView object;
    remaining_task_stages::SelectedState& selected;
    selected_task_advance::State& selected_advance;
    identity_task_stages::State& identity;
    identity_task_advance::State& identity_advance;
    auxiliary_tasks::State& auxiliary;
    remaining_task_stages::AuxiliaryState& auxiliary_stage;
    auxiliary_task_advance::State& auxiliary_advance;
    read_task_tables::Primary& primary;
    remaining_task_stages::PrimaryObjectState& primary_objects;
    secondary_tasks::State& secondary;
    secondary_task_stages::State& secondary_stage;
    spatial_tasks::State& spatial;
    remaining_task_stages::SpatialState& spatial_stage;
    cluster_tasks::State& cluster;
    cluster_task_stages::State& cluster_stage;
    cluster_task_advance::State& cluster_advance;
    reference_tasks::State& reference;
    split_task_stages::State& split;
    std::uint64_t& split_last_reset; //2A7618
};
struct TaskEnvironment {
    const classification_tables::Catalog& catalog;
    const read_task_tables::Memory& memory;
    const object_task_reset::Memory& reset_memory;
    const basic_task_stages::Notice& world_notice;
    const remaining_task_stages::Diagnostic& diagnostic;
    const identity_task_stages::Notice& identity_notice;
    const identity_task_advance::Notice& identity_advance_notice;
    const auxiliary_task_advance::Notice& auxiliary_notice;
    const recovered::StartupEnvironment& registry;
    object_task_stages::BoundsView default_bounds;
};
class TaskBindings {
public:
    TaskBindings(Cycle&,TaskOwners,TaskEnvironment);
    TaskBindings(const TaskBindings&)=delete;
    TaskBindings& operator=(const TaskBindings&)=delete;
    void execute(); // refresh canonical aliases even when no task callback runs
    TaskStages tables();
    std::uint8_t begin(unsigned);
    void prepare(unsigned);
    void consume(unsigned);
    std::uint8_t advance(unsigned,std::uint8_t*);
private:
    Cycle& cycle_;
    TaskOwners owners_;
    TaskEnvironment environment_;
    void aliases();
    remaining_task_stages::PointerTransform transform();
    static std::uint64_t decode(void*,std::uint64_t);
};
}
