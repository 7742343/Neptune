#pragma once
#include "../basic_task_stages/basic_task_stages.hpp"
#include "../entity_task_stages/entity_task_stages.hpp"
#include "../object_task_stages/object_task_stages.hpp"
#include "../object_task_reset/object_task_reset.hpp"
#include "../secondary_task_stages/secondary_task_stages.hpp"
#include "../spatial_tasks/spatial_tasks.hpp"
#include "../split_task_stages/split_task_stages.hpp"

namespace neptune::task_scheduler {
using Memory=read_task_tables::Memory;
// Return value means this scheduled task is finished. The out byte is written
// only on completion; its original meaning is whether to retain the request
// timestamp. There is no implicit-success implementation for missing tasks.
using Advance=std::uint8_t(*)(void*,std::uint8_t*);
struct Advances {void* user;std::array<Advance,14> functions;};
inline constexpr std::array<std::uint32_t,14> advance_rvas={
    0x4c5c8,0x4e0bc,0x4f0b0,0x4d964,0x53420,0x5173c,0x4f394,
    0x4e438,0x51094,0x4d268,0x4c0f4,0x4ac74,0x53b40,0x4a74c};
void finish(business::ReadSchedule&,const Advances&); // complete 4C570
std::uint8_t world(read_tasks::State&,basic_task_stages::State&,frame_reads::State&,std::uint8_t*); // task1 4E0BC
std::uint8_t controls(read_tasks::State&,basic_task_stages::State&,frame_reads::State&,std::uint8_t*); // task2 4F0B0
void cache_entity_kind(entity_task_stages::State&,std::uint32_t generation,std::uint64_t,std::uint8_t,const Memory&); // 74B6C
std::uint8_t entity(read_tasks::State&,entity_task_stages::State&,frame_reads::State&,const classification_tables::Catalog&,std::uint8_t*); // task3 4D964
void select_object_count(read_tasks::State&,object_task_reset::State&,frame_reads::State&); // 4868C
std::uint8_t object(read_tasks::State&,object_task_stages::StateView,object_task_reset::State&,frame_reads::State&,std::uint8_t*); // task4 53420
std::uint8_t primary(read_task_tables::Primary&,std::uint32_t end,frame_reads::State&,const Memory&,std::uint8_t*); // task8 51094; end=2A6E8C
std::uint8_t secondary(secondary_tasks::State&,secondary_task_stages::State&,frame_reads::State&,reference_tasks::State&,const Memory&,std::uint8_t*); // task9 4D268
std::uint8_t spatial(spatial_tasks::State&,std::uint32_t end,reference_tasks::State&,const Memory&,std::uint8_t*); // task10 4C0F4; end=2A6FA4
std::uint8_t reference(reference_tasks::State&,basic_task_stages::State&,std::uint8_t*); // task12 53B40
std::uint8_t split(read_tasks::State&,split_task_stages::State&,frame_reads::State&,std::uint64_t& last_reset,std::uint8_t*); // task13 4A74C; last_reset=2A7618
// Missing, not disguised by Advances: task0's protected body and the complete
// task5/6/7/11 finalization consumers. They must be recovered before full binding.
}
