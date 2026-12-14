#pragma once
#include "../position_sharing_reset/position_sharing_reset.hpp"
#include <cstdint>
namespace neptune::business_read_cycle {
struct SharingLocalState {
    std::int64_t last_poll{}; //2A7AC8
    float last_world_time{}; //2A7AD4
    std::int64_t last_send{}; //2A7AD8
    float discrepancy_world_time{}; //2A7AE0
    std::int64_t discrepancy_since{}; //2A7AE8
    std::int32_t stable_count{}; //2A7AF0
    std::uint8_t was_connected{}; //2A7AF4
};
//Local disconnected continuation of5660F..56AE4. Original remote identity
//publication and send producers are removed by scope, not emulated as success.
//Returns false without mutation if a remote producer is actually present.
bool update_offline_sharing(SharingLocalState&,position_sharing::State&,std::int64_t now);
}
