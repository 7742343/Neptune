#pragma once
#include "final_controls.hpp"
#include "aim_target_points.hpp"
#include "actor_draw.hpp"
#include "vehicle_selection.hpp"
#include "projectile_selection.hpp"
namespace neptune::business_read_cycle {
struct FinalTargetState {
    std::uint8_t auxiliary,vehicle_selected,forced_actor; //2A7580/1/2
    AimVector position;float distance; //2A7588..94
    std::uint32_t selected_bone; //20AD54
};
struct FinalTargetContext {
    FinalTargetState& state;
    MotionHistory& motion; //canonical287780
    const FinalControlState& controls;
    const VehiclePartCandidate& vehicle;
    const ProjectileCandidate& projectile;
    const ActorDrawState& actors;
    const ActorAimState& aim;
    const std::uint8_t& selected_valid; //2C3E94
    const frame_reads::World& world;
    const SelectedProjectionState& selected;
};
// Complete[5E02A,5E3E6). Returns the updated frame-local held flag.
// A missing target intentionally preserves position,distance and auxiliary.
bool select_final_target(FinalTargetContext&,bool held);
}
