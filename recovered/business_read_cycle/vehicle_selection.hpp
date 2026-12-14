#pragma once
#include "item_draw.hpp"
#include "object_view.hpp"
namespace neptune::business_read_cycle {
struct VehiclePartCandidate {
    frame_reads::Primary* vehicle;
    std::uint64_t address;
    std::array<float,3> position;
    float score;
}; //Original frame-local result, not a persistent mirror.
struct VehicleSelectionContext {
    ItemDrawContext& common;
    const ObjectState& object;
    const ObjectViewState& view;
    const float& screen_center_x;const float& screen_center_y;
    ui::interaction::Keys& keys;
};
// [59C76,5A59B), includes canonical frame.active_primary publication at5A594.
VehiclePartCandidate select_vehicle_parts(VehicleSelectionContext&);
}
