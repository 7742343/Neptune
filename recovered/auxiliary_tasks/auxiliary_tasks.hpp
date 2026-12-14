#pragma once
#include "../read_task_tables/read_task_tables.hpp"
namespace neptune::auxiliary_tasks {
using Memory=read_task_tables::Memory;
using Node=frame_reads::Record<0x80>;
struct State {
    Node* buckets;Node** due;std::int32_t capacity,due_count; // 2A6DB0,2A6E40,2A6DB8,2A6E48
    std::uint32_t expired;Node** all;std::int32_t all_count,all_capacity; // 2A6E50/58,2A6D90,2A6E60
    std::uint64_t selected;std::uint32_t generation_snapshot; // 2A6D98,2A7940
    std::uint8_t enabled;std::uint32_t phase,index; // 2A5415,2A6E64/4C
};
void prepare(State&,frame_reads::State&,const Memory&); // 6A1E8
void compact(State&,business::ActorTable&,const Memory&); // 6A018 including actual actor mark/prune
std::uint8_t begin(State&,frame_reads::State&,business::ActorTable&,const Memory&); // 4F054, task 7
}
