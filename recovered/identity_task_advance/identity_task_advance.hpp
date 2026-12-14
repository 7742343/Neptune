#pragma once
#include "../identity_task_stages/identity_task_stages.hpp"
namespace neptune::identity_task_advance {
using Node=object_task_reset::LargeNode;
using SmallNode=object_task_reset::SmallNode;
using Memory=object_task_reset::Memory;
struct AccountFlag {
    std::uint8_t valid,flags;std::uint16_t retained;
    std::uint32_t identifier,generation,padding;AccountFlag* next;
};
static_assert(sizeof(AccountFlag)==0x18&&offsetof(AccountFlag,next)==0x10);
using Tracked=frame_reads::Record<0xb0>;
struct State {
    AccountFlag* account_flags;std::uint32_t account_generation; // 28F0D8,28F108
    Tracked* tracked; // 2A70F8,256 buckets
    std::uint16_t named_count,flagged_count; // 2A5D1C,2A5D2C
    std::uint8_t selected_kind; // 2A5485
};
enum class Diagnostic:std::uint32_t {account,partner,observer_begin,observer_death,observer_team,observer_range,team_range};
struct Appearance {
    std::uint32_t key;
    std::array<char,80> name;std::array<char,128> account;std::array<char,32> clan;
    // PlayerId,Team,Squad,Ping,Kills,Tier,Level,Rep,Partner,Platform,
    // Inactive,Killed,IsABot,IsSpectator,OnlySpectator, in original format order.
    std::array<std::int32_t,15> values;double damage;
};
// These are local diagnostic/event output ports, never authentication or
// server-result providers. There are no default success/no-op implementations.
struct Notice {
    void* user;
    void(*diagnostic)(void*,Diagnostic,const char16_t*,std::uint32_t);
    void(*appeared)(void*,const Appearance&);
    void(*disappeared)(void*,std::uint32_t);
};
AccountFlag* lookup_flags(State&,std::uint32_t); // full1A324
void insert_identifier(object_task_reset::State&,std::uint32_t,Node*,const Memory&); //6A61C
void insert_name(object_task_reset::State&,std::uint32_t,Node*,const Memory&); //54068
void update_tracked(State&,const read_tasks::State&,const frame_reads::State&,const Node&,const Memory&); //730C0
void finalize(object_task_reset::State&,read_tasks::State&,frame_reads::State&,State&,const Notice&); //50FB0
// Complete task6 advance4F394, including actual identity-data validation,
// account flags, indices, observer tracking and teammate selection. me_hash is
// the caller's shared2A5CC4 value; no unsynchronized private copy is introduced.
std::uint8_t advance(object_task_reset::State&,read_tasks::State&,frame_reads::State&,
                     identity_task_stages::State&,State&,std::uint32_t me_hash,
                     const Memory&,const Notice&,std::uint8_t* retain);
}
