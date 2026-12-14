#pragma once
#include "../reference_tasks/reference_tasks.hpp"
namespace neptune::secondary_tasks {
using Memory=read_task_tables::Memory;
using Node=frame_reads::Secondary;
struct State {
    Node* buckets;Node** due;std::int32_t capacity,due_count;std::uint32_t expired;
    // 2A6F48/50/58/5C/6C
    std::int32_t all_capacity,reference_count;std::uint32_t reference_generation;
    // 2A6F78,2A6F40,2A6F38; all list/count belongs to frame_reads::State.
    std::uint32_t generation_snapshot,phase,index,batch_size;std::uint8_t active;
    // 2A794C,2A6F7C,2A6F60/68,2A5477
};
int compare(const void*,const void*); // 32F38, pointer-to-node arguments
void prepare(State&,frame_reads::State&,const Memory&); // 54770
void compact(State&,frame_reads::State&,reference_tasks::State&,const Memory&); // 54498
std::uint8_t begin(State&,frame_reads::State&,reference_tasks::State&,const Memory&); // 4D8CC, task9
}
