#pragma once
#include "../cluster_tasks/cluster_tasks.hpp"
#include "../classification_tables/classification_tables.hpp"
namespace neptune::cluster_task_stages {
using Node=cluster_tasks::Node;using Memory=read_task_tables::Memory;
struct Classification {std::uint64_t address;std::uint32_t* identifier;std::uint8_t* kind;};
static_assert(sizeof(Classification)==24);
struct State {
    std::int32_t end; // 2A711C
    Classification* classifications;std::int32_t classification_count,classification_end,classification_batch;
    // 2A7148/50/5C/60; index is cluster_tasks.tertiary_index
    std::uint64_t* addresses;std::uint64_t** references;float** positions;
    // 2A7170/80/88; count is cluster_tasks.secondary_index
    std::int32_t index,result_end,batch; // 2A7190/94/98
    std::uint8_t no_lists,no_items,no_first_identifiers; // 2A5495/96/97
};
void prepare(cluster_tasks::State&,State&,const frame_reads::Reader&); // 4B2D4
void consume(cluster_tasks::State&,State&,frame_reads::State&,const classification_tables::Catalog&); // 4B5E0
}
