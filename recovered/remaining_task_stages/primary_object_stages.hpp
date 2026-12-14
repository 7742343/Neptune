#pragma once
#include "remaining_task_stages.hpp"
namespace neptune::remaining_task_stages {
struct PrimaryObjectState {std::int32_t end;}; // 2A6E8C
void prepare_primary_objects(read_task_tables::Primary&,PrimaryObjectState&,const frame_reads::Reader&); // 510F8, task8
void consume_primary_objects(read_task_tables::Primary&,PrimaryObjectState&,frame_reads::State&,const PointerTransform&); // 512D8
}
