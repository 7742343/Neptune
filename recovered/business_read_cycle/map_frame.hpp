#pragma once
#include "post_primary.hpp"
#include "map_actors.hpp"
#include "../frame_followup/frame_followup.hpp"
#include "../render_options/render_options.hpp"
namespace neptune::business_read_cycle {
struct MapFrameContext {
    MapActorContext& actors;
    const frame_followup::State& followup;
    const render_options::State& render;
    const PostPrimaryState& post_primary;
    // The original 2A7570 is Cache::first. It points at a full 0x30-byte
    // Entry, including the default Cache::sentinel; never a 16-byte Bounds.
    const object_names::Cache& worlds;
};
enum class MapFrameRoute:std::uint32_t {final_selection=0x5dcc3,frame_tail=0x56386};
// Complete [5B4EF,5DCC3). Whole-map completion skips the final aim stage.
MapFrameRoute draw_map_frame(MapFrameContext&);
}
