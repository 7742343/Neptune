#pragma once
#include "aim_controller.hpp"
#include "aim_support.hpp"
namespace neptune::business_read_cycle {
struct AimActivationFlags {
    std::uint8_t vehicle_retained; //2A75D6; actor equivalent remains ActorAimState::retained
    std::uint8_t trigger_active,trigger_latched; //2A7626/27
    std::uint8_t fire_active,fire_latched,fire_suppressed; //2A7645/46/47
};
struct AimActivationState {
    AimVector original_position; //2C3FA0..A8
    std::int64_t outside_ticks,ramp_ticks; //2C3FB8/C0
    std::uint8_t ramp_held; //2C3FC8
    std::int64_t fire_ticks; //2C3FD0
};
struct AimActivationFrame {
    std::uint8_t controller_used,aim_active,trigger_path; //R14B,RBP+66A0,RBP-14
    AimVector projected; //RBP+20
    draw::Point movement,offsets; //RBP+66A8,RBP+6698
    std::uint32_t marker_color; //RBP+1B0, retained when vehicle_selected
};
struct AimActivationContext {
    AimActivationFlags& flags;
    AimActivationState& state;
    AimActivationFrame& local;
    AimSmoothingState& smoothing;
    AimControllerContext& controller;
    ActorAimState& aim;
    BoneState& bones;
    const VehiclePartCandidate& vehicle;
    const ProjectileCandidate& projectile;
    const std::uint8_t& selected_valid; //2C3E94
    const std::uint8_t& aim_enabled; //BusinessHotkeyState20AD58
    const std::uint8_t& menu_visible; //2E8204
    ui::interaction::Keys& keys;
    geometry::OcclusionContext& geometry;
    draw::Writer& writer;
};
// Complete[5E3E6,5ED57). Preserves all gate short-circuiting and retained flags.
// The caller initializes frame-local flags at5DCC3 and shares them downstream.
void activate_aim(AimActivationContext&,bool held);
}
