#pragma once
#include "post_primary.hpp"
#include "actor_draw.hpp"
namespace neptune::business_read_cycle {
struct RetainedTargetState {
    std::int8_t kind=-1; //20ADB0, original initialized byte FF
    Actor* actor=nullptr; //2C77F8
    frame_reads::Primary* vehicle=nullptr; //2C7800
    std::array<float,3> peer_position{}; //2C7808..10
    std::uint8_t peer_index=0,previous_q=0,previous_e=0; //2C7814/15/16
};
enum class RetainedTargetRoute:std::uint32_t {select_position=0x63186,after_selection=0x65f7a};
struct RetainedTargetDecision {
    RetainedTargetRoute route;
    std::uint8_t primary,vehicle,marker,any,q_edge,e_edge;
};
struct RetainedTargetContext {
    RetainedTargetState& state;
    const frame_reads::State& frame;
    const frame_results::Outputs& camera;
    const std::uint8_t& menu_visible;
    const config::Storage& options;
    ui::interaction::Keys& keys;
    position_sharing::State& sharing;
    const web_radar_producer::PeerView& peers;
    const PostPrimaryState& post;
    const ActorAimState& aim;
    const VehicleCandidate& vehicle;
};
// [62ED1,63186), including original disabled cleanup [65F37,65F7A).
// Only local state and input are consumed; no peer/network producer is started.
RetainedTargetDecision prepare_retained_target(RetainedTargetContext&);
struct RetainedTargetPosition {
    std::array<float,3> point{}; //frame-local rbp-40
    std::int8_t preview_kind=-1; //frame-local rbp+6698
};
//[63186,635B2). The limit is the caller's original rbp+60 value, not an
//invented maximum. Actor score comes from the same draw pass as aim.target.
RetainedTargetPosition select_retained_position(RetainedTargetContext&,
    const RetainedTargetDecision&,float limit,const ActorDrawState&);
}
