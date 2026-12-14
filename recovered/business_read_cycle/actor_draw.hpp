#pragma once
#include "../web_radar_producer/web_radar_producer.hpp"
#include "actor_annotations.hpp"
#include "actor_visibility.hpp"
#include "motion_history.hpp"
#include "object_view.hpp"

#include "../font_cache/font_cache.hpp"
namespace neptune::business_read_cycle {
struct ActorDrawState {
    float score;Actor* selected; //2C3E34/38
    float fallback_score;Actor* fallback; //2C3E40/48
    std::uint8_t prefer_downed; //2C3E50
    ActorTextMetrics text; //2C3E54..68
    std::array<std::uint32_t,6> colors; //2C3E6C..80
    std::uint32_t nearby_count;Actor* nearest;std::int32_t nearest_distance; //2C3E84/88/90
};
struct ActorAimState {
    Actor* target; //2A6FE8, published after actor traversal
    std::uint8_t retained,retained_horizontal; //2A75D7,2A7624
};
struct ActorDrawContext {
    ItemDrawContext& common;
    ActorVisibilityContext& visibility;
    web_radar_producer::Context& radar; //Only local identity/team lookups; never publishes.
    const ActorState& actors;
    const MotionHistory& motion; //28A9C0 selected actor history
    const ObjectState& object;
    const ObjectViewState& view;
    ActorDrawState& state;
    ActorAimState& aim;
    font::FontCache& fonts;
    const std::uint8_t& blocked; //287681
    const std::int64_t& draw_ticks; //2E7F60
    const std::int64_t& clock_divisor; //28F020
    const float& center_x;const float& center_y; //2876A0/A4
};
//4348 does not return early when depth is small: its initial zero write is
//overwritten by the subsequent projection/clamp, exactly as in the original.
void project_clamped(const float*,draw::Point&,float,const frame_results::Outputs&,
                     const ProjectionState&,const render_metrics::State&);
void draw_actor(Actor&,ActorDrawContext&); //Complete34D00
void draw_inactive_actor_damage(Actor&,ActorDrawContext&); //Complete32EAC
}
