#pragma once
#include "../frame_followup/frame_followup.hpp"
#include "../frame_results/frame_results.hpp"
#include "../auxiliary_task_advance/auxiliary_task_advance.hpp"
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <windows.h>

namespace neptune::business_read_cycle {
using Actor=business::Actor;
using Identity=object_task_reset::LargeNode;
// Native globals shared with task7/task0 and the existing sharing owner.
// Only references: no periodically synchronized copy in the application.
struct ActorSources {
    const std::uint64_t& selected_address;
    const std::uint32_t& me_hash;
    const std::uint64_t& names;
    const std::uint32_t& name_count;
    const std::uint8_t& team_interval_enabled;
    LONG& team_interval;
};
struct ActorState {
    std::uint64_t selected_address; // 2A6D98
    Actor* focused; // 2A6FF0
    std::uint32_t me_hash,selected_identity; // 2A5CC4,2A7980
    std::uint8_t force,team_interval_enabled; // 28769C,296909
    std::int32_t team_interval; // 29F85C, original atomic compare-exchange load
    std::uint64_t names;std::int32_t name_count; // 2A52F0/2A52F8
    std::uint8_t write_mode_a,write_mode_b;std::uint32_t device_id; // 287685/6,28F040
    std::array<std::uint8_t,12> write_a,write_b; // 20AD60/70
    // Standalone fields above remain for original-code differential adapters.
    // The immutable application binding below always reads actual producers.
    const ActorSources* sources=nullptr;
    std::uint64_t selected_address_value() const noexcept{return sources?sources->selected_address:selected_address;}
    std::uint32_t me_hash_value() const noexcept{return sources?sources->me_hash:me_hash;}
    std::uint64_t names_value() const noexcept{return sources?sources->names:names;}
    std::int32_t name_count_value() const noexcept{return sources?std::bit_cast<std::int32_t>(sources->name_count):name_count;}
    std::uint8_t team_interval_enabled_value() const noexcept{return sources?sources->team_interval_enabled:team_interval_enabled;}
    std::int32_t read_team_interval() noexcept{
        if(sources)return InterlockedCompareExchange(&sources->team_interval,0,0);
        std::int32_t value=0;std::atomic_ref<std::int32_t>(team_interval).compare_exchange_strong(value,0);return value;
    }
};
Identity& identity(object_task_reset::State&,std::uint64_t,std::uint32_t); // full53F54
// The original visitors are tiny closure thunks. These are their full native
// bodies, retaining byte-level Actor state and using the real scatter wrappers.
void actor_prepare_first(Actor&,frame_reads::State&,object_task_reset::State&,
                         ActorState&,const frame_reads::Reader&); //32FB8 ->36AB0
void actor_consume_second(Actor&,frame_reads::State&); //338BC ->3D070
// This is not a replacement main loop or a claim that all54A28 is recovered.
}
