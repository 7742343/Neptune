#pragma once
#include "../read_tasks/read_tasks.hpp"
#include "../classification_tables/classification_tables.hpp"
namespace neptune::split_task_stages {
using Memory=read_task_tables::Memory;
struct CacheNode {std::uint64_t value;std::uint32_t generation,split_generation;std::uint64_t address;CacheNode* next;};
static_assert(sizeof(CacheNode)==0x20);
struct State {
    struct {std::uint64_t address;std::int32_t count;} list; // 2A71B8/C0
    std::uint64_t* entries;std::uint32_t* identifiers;std::int32_t* unknown;std::int32_t capacity;
    // 2A71C8/D0/D8/E0
    std::uint64_t page_address;std::int32_t remaining,page_count;std::uint64_t* page;
    // 2A71F0/F8/FC,2A7200
    std::int32_t unknown_count,unknown_index,unknown_end; // 2A7208/C/10
    CacheNode* cache;std::int64_t interval; // 2A7218,209010
};
std::uint64_t lookup(read_tasks::State&,State&,std::uint32_t,std::uint64_t); // 48298
void insert(read_tasks::State&,State&,std::uint32_t,std::uint64_t,std::uint64_t,const Memory&); // 483BC
void prepare(read_tasks::State&,State&,const frame_reads::Reader&); // 4A86C
void consume(read_tasks::State&,State&,classification_tables::Tables&,const classification_tables::Catalog&); // 4A9B4
}
