#pragma once
#include "../frame_reads/frame_reads.hpp"
#include <cstddef>
#include <cstdint>
namespace neptune::read_task_tables {
struct Memory {
    void* user;
    void*(*allocate)(void*,std::size_t); // B46F0, must not return on allocation failure
    void*(*reallocate)(void*,void*,std::size_t); // B4E5C, same failure contract
};
struct Primary {
    frame_reads::Primary* buckets; // 2A6E70: 64 inline buckets plus collision chains
    frame_reads::Primary** due;std::int32_t capacity,due_count; // 2A6E78/80/84
    std::uint32_t expired;std::int32_t all_capacity; // 2A6E94 / 2A6EA0
    std::uint32_t generation_snapshot;std::uint8_t active; // 2A7944 / 2A5475
    std::uint32_t phase,index,batch_size; // 2A6EB0 / 2A6E88 / 2A6E90
};
void prepare_primary(Primary&,frame_reads::State&,const Memory&); // 742C0
void compact_primary(Primary&,frame_reads::State&,const Memory&); // 740E8
std::uint8_t begin_primary(Primary&,frame_reads::State&,const Memory&); // 515B4, task 8
}
