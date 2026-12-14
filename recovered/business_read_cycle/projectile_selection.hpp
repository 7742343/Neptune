#pragma once
#include "item_draw.hpp"
#include "object_view.hpp"
#include "geometry_occlusion.hpp"
namespace neptune::business_read_cycle {
struct ProjectileCandidate {frame_reads::Primary* node;float score;}; //54A28 frame locals RBP+10/1E0
struct ProjectileSelectionContext {
    ItemDrawContext& common;
    const ObjectState& object;
    const ObjectViewState& view;
    const float& screen_center_x;const float& screen_center_y; //canonical 2876A0/A4
    geometry::OcclusionContext& geometry;
};
ProjectileCandidate select_projectile(ProjectileSelectionContext&); //[59A43,59C76)
}
