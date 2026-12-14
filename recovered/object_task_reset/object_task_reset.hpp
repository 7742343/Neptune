#pragma once
#include "../read_tasks/read_tasks.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
namespace neptune::object_task_reset {
struct Memory {void* user;void*(*allocate)(void*,std::size_t);void(*release)(void*,void*);};
struct SmallNode {std::uint32_t key,retained;std::uint64_t value;SmallNode* next;};
struct LargeNode {std::uint64_t key;std::array<std::uint8_t,0x190> retained;LargeNode* next;};
static_assert(sizeof(SmallNode)==0x18&&sizeof(LargeNode)==0x1a0);
struct State {
    LargeNode* large;SmallNode* first;SmallNode* second; // 2A5D80/78/70
    std::array<std::uint8_t,2> flags; // 2A5416/17
    LargeNode current;std::uint8_t available,auxiliary_ready; // 2A5F30,2A5415,2A5486
    std::uint64_t auxiliary; // 2A70F0
    char16_t* text;std::uint32_t text_capacity,text_length,text_state; // 2A5CD8,2A5CE4/E0,2A5CD4
    std::uint32_t generation;std::uint8_t phase; // 2A5D08,2A542C
    std::uint64_t last_reset;std::uint16_t marker_a,marker_b; // 2A75F8,20AD44/48
};
void reset_first(State&,const Memory&); // 6A580, 128 inline buckets
void reset_second(State&,const Memory&); // 53FC0, 256 inline buckets
void reset(State&,read_tasks::State&,frame_reads::State&,const Memory&); // 6A6F8
void expire(State&,read_tasks::State&,frame_reads::State&,const Memory&); // 50408
std::uint8_t begin(State&,read_tasks::State&,frame_reads::State&,const Memory&); // 50F7C, task 6
}
