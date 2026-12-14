#pragma once
#include "actor_draw.hpp"
namespace neptune::business_read_cycle {
struct ActorFrameContext {
    ActorDrawContext& drawing;
    business::ActorTable& actors;
    ui::interaction::Keys& keys;
    const std::uint8_t& suppress_actors; //291B97, live owner
    std::uint8_t& selected_valid; //2C3E94, true only for primary selection
};
// [5A59B,5A9F2). The preceding 5A594 active_primary write belongs to
// select_vehicle_parts. Nearest is deliberately retained when count is reset.
void draw_actor_frame(ActorFrameContext&);
}
