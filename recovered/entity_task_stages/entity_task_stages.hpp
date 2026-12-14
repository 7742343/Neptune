#pragma once
#include "../read_tasks/read_tasks.hpp"
#include "../read_task_tables/read_task_tables.hpp"
namespace neptune::entity_task_stages {
using Memory=read_task_tables::Memory;
struct CacheEntry {
    std::uint64_t address;std::uint8_t kind,valid;std::uint16_t retained;
    std::uint32_t seen,classified,padding;CacheEntry* next;
};
static_assert(sizeof(CacheEntry)==0x20&&offsetof(CacheEntry,next)==0x18);
struct State {
    struct List {std::uint64_t address;std::int32_t count;std::uint32_t retained;} list; // 2A53A8/B0
    std::uint64_t* entries;std::uint8_t* kinds;std::int32_t capacity,index; // 2A53B8/C0/C8/CC
    std::array<std::uint64_t,2> pending;std::array<std::uint32_t,2> identifiers; // 2A53D0/E0
    std::uint64_t first,second,first_level,first_result,second_result; // 2A53E8/F0/F8,2A5400/08
    std::uint8_t mask,unknown,requests;CacheEntry* cache; // 2A5384,2A52FE/FF,2A5418
};
std::uint8_t cached_kind(State&,std::uint32_t generation,std::uint64_t); // 74A50
void prepare(read_tasks::State&,State&,const frame_reads::Reader&); // 4DBC0
void consume(read_tasks::State&,State&,const Memory&); // 4DDEC
}
