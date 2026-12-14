#pragma once
#include "../reference_tasks/reference_tasks.hpp"
namespace neptune::spatial_tasks {
using Memory=read_task_tables::Memory;
using Node=frame_reads::Record<0x48>;
struct Key {std::int32_t x,y,z;std::uint32_t retained;std::uint64_t address;};
static_assert(sizeof(Key)==0x18);
struct State {
    Node* buckets;Node** due;std::int32_t capacity,due_count;std::uint32_t expired;
    // 2A6F88/90/98/9C/AC
    Node** all;std::int32_t all_capacity;Key* keys;std::int32_t key_capacity;std::uint32_t reference_generation;
    // 2A6FB0/B8/C0/C8/CC
    std::int32_t all_count;std::uint32_t generation_snapshot;std::uint8_t active;
    // 2A6F80,2A7950,2A5484
    std::uint32_t phase,index,batch_size; // 2A6FD0,2A6FA0/A8
};
void prepare(State&,frame_reads::State&,const Memory&); // 49574
void compact(State&,reference_tasks::State&,const Memory&); // 49200, original grid-key Shell sort
std::uint8_t begin(State&,frame_reads::State&,reference_tasks::State&,const Memory&); // 4C4D8, task10
}
