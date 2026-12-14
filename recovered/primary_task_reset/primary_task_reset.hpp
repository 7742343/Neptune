#pragma once
#include "../remaining_task_stages/remaining_task_stages.hpp"
#include "../remaining_task_stages/selected_stages.hpp"
#include "../split_task_stages/split_task_stages.hpp"
#include "../secondary_tasks/secondary_tasks.hpp"
#include "../cluster_tasks/cluster_tasks.hpp"
#include "../auxiliary_tasks/auxiliary_tasks.hpp"
#include "../entity_task_stages/entity_task_stages.hpp"
#include "../object_task_stages/object_task_stages.hpp"
#include "../identity_task_advance/identity_task_advance.hpp"

namespace neptune::primary_task_reset {
using Memory=object_task_reset::Memory;
// B2308 is a six-argument CreateThread wrapper, not _beginthreadex.
// The original adapter requires the real 73CF8 dispatcher entry. There is no
// empty/default thread body and no successful remote-result provider here.
using ThreadStart=std::uint32_t(*)(void*);
struct Threads {
    void* user;
    std::uintptr_t(*create)(void*,void*,std::size_t,ThreadStart,void*,std::uint32_t,std::uint32_t*);
    bool(*close)(void*,std::uintptr_t);
    ThreadStart remote_rank_dispatcher;
};
// All mutable state is owned by the recovered producer/consumer modules.
// available (2A5415) is canonical in identity_reset and synchronized to
// auxiliary.enabled after the actual 6A6F8 reset. See NOTES.md for aliases.
struct Owners {
    read_tasks::State& tasks;
    frame_reads::State& frame;
    split_task_stages::State& split;
    secondary_tasks::State& secondary;
    spatial_tasks::State& spatial;
    cluster_tasks::State& cluster;
    reference_tasks::State& reference;
    remaining_task_stages::SelectedState& selected;
    auxiliary_tasks::State& auxiliary;
    identity_task_advance::State& identity;
    object_task_reset::State& identity_reset;
    read_task_tables::Primary& primary;
    entity_task_stages::State& entity;
    remaining_task_stages::PrimaryState& primary_stage;
    object_task_stages::StateView object_stage;
    object_task_stages::BoundsView default_bounds;
};
void reset_split(split_task_stages::State&,const Memory&); // 48318
void reset_addresses(frame_reads::State&,const Memory&); // 69978
void reset_secondary(secondary_tasks::State&,frame_reads::State&,const Memory&); // 54654
void reset_spatial(spatial_tasks::State&,const Memory&); // 494C0
void reset_cluster(cluster_tasks::State&,const Memory&); // 48B3C
void reset_reference(reference_tasks::State&,const Memory&); // 74610
void reset_selected(remaining_task_stages::SelectedState&,read_tasks::State&,const Memory&); // 5418C
void reset_primary(read_task_tables::Primary&,frame_reads::State&,const Memory&); // 741F8
void reset_entity(entity_task_stages::State&,read_tasks::State&,const Memory&); // 74AB4

// Local policy: identical tracked allocation/clear, no remote-ranking thread.
// Previously obtained rank payload/flags are not invented or overwritten.
void reset_tracked(identity_task_advance::State&,const Memory&); // local 72FAC
void reset_auxiliary(auxiliary_tasks::State&,identity_task_advance::State&,const Memory&); // local 6A12C
void reset_caches(Owners&,const Memory&); // local 540E8
void reset(Owners&,const Memory&); // local 5437C

// Original behavior is separate so local callers cannot accidentally start
// server-dependent workers. These functions are a reference adapter only.
void reset_tracked_original(identity_task_advance::State&,const Memory&,const Threads&);
void reset_auxiliary_original(auxiliary_tasks::State&,identity_task_advance::State&,const Memory&,const Threads&);
void reset_caches_original(Owners&,const Memory&,const Threads&);
void reset_original(Owners&,const Memory&,const Threads&);
struct TrackedCounts {std::uint32_t active,ready,failed_or_backoff;};
// Local, read-only form of 73058(32FD0); no 300-second remote watchdog.
TrackedCounts count_tracked(const identity_task_advance::State&);
}
