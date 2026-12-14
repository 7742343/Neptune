#pragma once
#include "actor_body_occlusion.hpp"
#include "../config_defaults/config_defaults.hpp"
namespace neptune::business_read_cycle {
struct ActorSkeletonContext {
    const config::Storage& options;
    ActorVisibilityContext& visibility;
    draw::Writer& writer;
};
// Complete40794: ring and skeleton strokes, then all16 filled body parts.
// Mixed skeleton edges update the actor's canonical5F8 projected-boundary array.
void draw_actor_skeleton(Actor&,bool occlusion,std::uint32_t visible,
    std::uint32_t occluded,std::uint32_t body_visible,std::uint32_t body_occluded,
    float stroke,ActorSkeletonContext&);
}
