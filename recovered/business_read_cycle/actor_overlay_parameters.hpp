#pragma once
#include "../config_defaults/config_defaults.hpp"
#include "../render_metrics/render_metrics.hpp"
namespace neptune::business_read_cycle {
struct ActorOverlayParameters {
    std::uint32_t visible,occluded,downed_visible,downed_occluded; //2C3E98..A4
    float stroke_scale,arrow_size,warning_font; //2C3EA8/AC/B0
};
static_assert(sizeof(ActorOverlayParameters)==28);
void prepare_actor_overlay(ActorOverlayParameters&,const config::Storage&,const render_metrics::State&); //[5A9F2,5AC92)
}
