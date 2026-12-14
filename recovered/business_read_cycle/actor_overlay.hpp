#pragma once
#include "actor_draw.hpp"
#include "actor_overlay_parameters.hpp"
#include "actor_skeleton.hpp"
namespace neptune::business_read_cycle {
struct ActorOverlayContext {
    ActorDrawContext& drawing;
    ActorOverlayParameters& parameters;
};
void draw_actor_overlay(Actor&,ActorOverlayContext&); //Complete37C1C/32FFC
enum class ActorOverlayRoute:std::uint32_t {immediate=0x5b4ef,suppressed=0x5b07c,warnings=0x5acb0};
// [5AC92,5ACB0), following prepare_actor_overlay. The warnings call is separate.
ActorOverlayRoute draw_actor_overlays(ActorOverlayContext&,business::ActorTable&,
                                     const std::uint8_t& suppress_actors);
}
