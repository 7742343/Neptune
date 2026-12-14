#pragma once
#include "../cluster_task_stages/cluster_task_stages.hpp"
namespace neptune::cluster_task_advance {
using Memory=read_task_tables::Memory;
using Node=cluster_tasks::Node;
struct Vote {std::int32_t identifier,score;};
static_assert(sizeof(Vote)==8);
struct State {
    std::int32_t classification_capacity,result_capacity; // 2A7154,2A7164
    Node** owners; // 2A7178, part of stage.addresses allocation
    std::int32_t primary_count;std::array<Vote,16> primary; // 2A7008,2A7010
    std::array<Vote,8> secondary;std::int32_t secondary_count; // 2A7090,2A70D0
    std::int32_t primary_identifier,primary_score,secondary_identifier,secondary_score; // 2A70D4/D8/DC/E0
};
void vote(State&,std::int32_t identifier); // 73EB8
void gather(cluster_tasks::State&,cluster_task_stages::State&,State&,const Memory&); // 48DAC
void commit(cluster_tasks::State&,const frame_reads::State&); // 48F0C
// Complete task11 advance 4AC74. Calls the actual recovered 4885C compaction;
// neither pointer transform nor unresolved task-finalization callback is used.
std::uint8_t advance(cluster_tasks::State&,cluster_task_stages::State&,State&,
    frame_reads::State&,reference_tasks::State&,const Memory&,std::uint8_t* retain);
}
