#pragma once
#include "aim_activation.hpp"
#include "post_read_preamble.hpp"
namespace neptune::business_read_cycle {
struct AimTriggerSample {std::int64_t ticks;std::uint8_t accepted;};
static_assert(sizeof(AimTriggerSample)==16);
struct AimTriggerState {
    std::int32_t last_ammunition{-1}; //20AD80
    std::int64_t last_fire_ticks{}; //20AD88
    std::array<AimTriggerSample,64> history{}; //2C3FE0, only ticks/accepted consumed
    std::int32_t next{},count{}; //2C43E0/E4
    ActorBodyPolygons polygons{}; //2C43F0
};
struct AimTriggerContext {
    AimTriggerState& state;
    AimActivationContext& activation;
    ActorVisibilityContext& visibility;
    const PostReadGate& gate;
};
// Complete[5ED57,5F2C7), including the history reset at5F2AB.
void update_aim_trigger(AimTriggerContext&);
}
