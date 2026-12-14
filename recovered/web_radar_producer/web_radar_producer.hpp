#pragma once
#include "../web_radar/web_radar.hpp"
#include "../business_read_cycle/business_read_cycle.hpp"
#include "../object_task_stages/object_task_stages.hpp"
#include "../identity_task_advance/identity_task_advance.hpp"
#include "../position_sharing_init/position_sharing_init.hpp"
#include "../config_defaults/config_defaults.hpp"

namespace neptune::web_radar_producer {
struct State {
    std::int64_t last=0;                       // 2D2388
    web_radar::Frame* current=nullptr;          // 2D2390
    float scale=0;                            // 2D2398
};
struct PeerPoint {
    std::uint8_t index;std::array<std::uint8_t,3> retained;
    float x,y,z;
};
static_assert(sizeof(PeerPoint)==16);
struct PeerView {
    std::array<PeerPoint,110> points{};         // 2C1710
    std::int32_t count=0;                      // 2C1DF0
};
// All input owners stay live. In particular the existing object bounds pointer,
// current-frame clock, selected team and radar connection are not snapshots.
struct Context {
    State& state;web_radar::State& radar;business::ActorTable& actors;
    frame_reads::State& frame;read_tasks::State& tasks;object_task_stages::StateView object;
    object_task_reset::State& identities;identity_task_advance::State& tracked;
    const config::Storage& config;const std::uint32_t& selected_identity;
    object_task_stages::BoundsView default_world;
    position_sharing::State& sharing;PeerView& peers;
};
struct Memory {void* user;void*(*resize)(void*,void*,std::size_t);};
std::int32_t mapped_team(const Context&,std::int32_t); //48834
std::uint32_t palette_color(std::int32_t);             //B1A60
std::uint64_t actor_color(const Context&,const business::Actor&); //47AEC
const identity_task_advance::Tracked* find_tracked(const Context&,std::uint32_t); //72F74
void emit_actor(Context&,business::Actor&,const Memory&); //338AC ->3CCBC
// Original [68BC2,69458), returning false only at the two early exits.
// Peer input is retained, but this module never starts an original server
// producer and never fabricates remote peers, permission or connection state.
bool publish(Context&,const Memory&);
}
