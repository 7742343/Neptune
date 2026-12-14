#pragma once
#include "../read_tasks/read_tasks.hpp"
#include "../spatial_tasks/spatial_tasks.hpp"
#include "../classification_tables/classification_tables.hpp"

namespace neptune::remaining_task_stages {
// The original consumers first test 2A6940, then call generated code at 5F2000
// with the encrypted pointer in RCX. The source-level implementation lives in
// ../pointer_transform and supplies its Program/evaluate through this callback.
// No identity/default transform is provided. `available` preserves the original
// shared gate; a valid current binding is still required to supply the program.
struct PointerTransform {
    std::uint64_t available; // 2A6940
    void* user;
    std::uint64_t(*apply)(void*,std::uint64_t);
};
struct PrimaryState {
    std::uint64_t module; // 28F060
    std::uint64_t names;std::uint32_t name_count; // 2A52E0/E8
    std::uint64_t previous_names;std::uint32_t previous_name_count; // 2A52F0/F8
    std::uint64_t instance,level; // 2A5300/08
    std::array<float,2> scalars; // 2A5310/14
    std::uint64_t camera,entity,controls,world; // 2A5318/20/28/30
    std::uint64_t object,root,list; // 2A5340/48/50
    std::uint32_t previous_identifier,identifier; // 2A5358/5C
    object_catalog::Entry* classification; // 2A5360
    std::uint64_t previous_root,previous_instance; // 2A6490/64A0
    std::array<float,2> previous_scalars; // 2876D0/D4
    const std::uint64_t* module_source=nullptr;
    std::uint64_t image_base()const noexcept{return module_source?*module_source:module;}
};
struct SpatialState {std::int32_t end;}; // 2A6FA4
void prepare_primary(read_tasks::State&,PrimaryState&,const frame_reads::Reader&); // 4CB68, task0
void consume_primary(read_tasks::State&,PrimaryState&,frame_reads::State&,
                     const classification_tables::Catalog&,const PointerTransform&); // 4CDDC
void prepare_spatial(spatial_tasks::State&,SpatialState&,const frame_reads::Reader&); // 4C158, task10
void consume_spatial(spatial_tasks::State&,SpatialState&,frame_reads::State&,
                     const PointerTransform&); // 4C2B0
}
