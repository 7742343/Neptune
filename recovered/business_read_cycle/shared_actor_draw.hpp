#pragma once
#include "post_primary.hpp"
#include "actor_draw.hpp"
namespace neptune::business_read_cycle {
struct SharedActorDrawContext {
    ActorDrawContext& drawing;
    const PostPrimaryState& post_primary; //live2C1DF4 buffer selector
};
// [5B05D,5B4EF). Consumes existing local PeerView/sharing owners only.
// No producer, network connection or successful peer state is fabricated.
void draw_shared_actors(SharedActorDrawContext&);
}
