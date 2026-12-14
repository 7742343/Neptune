#pragma once
#include "../spatial_tasks/spatial_tasks.hpp"
namespace neptune::cluster_tasks {
using Memory=read_task_tables::Memory;
using Node=frame_reads::Record<0xc8>;
using Key=spatial_tasks::Key;
struct State {
    Node* buckets;Node** due;std::int32_t capacity,due_count;std::uint32_t expired;
    // 2A7000,2A7108/10/14/24
    Node** all;std::int32_t all_capacity;Key* keys;std::int32_t key_capacity;
    // 2A7128/30/38/40
    std::uint32_t reference_generation;std::int32_t all_count,reference_count;
    // 2A7144,2A6FF8/FC
    std::uint32_t generation_snapshot,phase,index,batch_size,secondary_index,tertiary_index;
    // 2A7954,2A71A8,2A7118/20,2A7168,2A7158
    std::int64_t frame_clock,started; // 2876C0,2A71A0
};
void prepare(State&,frame_reads::State&,const Memory&); // 48C94
void compact(State&,reference_tasks::State&,const Memory&); // 4885C
std::uint8_t begin(State&,frame_reads::State&,reference_tasks::State&,const Memory&); // 4C05C, task11
}
