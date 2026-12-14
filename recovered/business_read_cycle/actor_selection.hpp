#pragma once
#include "business_read_cycle.hpp"
#include "../identity_task_advance/identity_task_advance.hpp"
namespace neptune::business_read_cycle {
struct ActorSelectionState {
    std::array<std::uint32_t,3> counts; //2A676C/70/74, wrapped INC
    std::uint64_t previous_detail; //2A7A98
    float nearest_distance; //2A7AA0
    Identity* selected_identity; //2A70E8
};
struct PlayerProfile {
    std::uint64_t stable_since;std::uint32_t current,published; //2A4908,2A4910,28F10C
    std::array<char,64> ascii_name; //28F110
    std::uint8_t active,stage; //28F150/151
};
void profile_active(PlayerProfile&,std::uint8_t); //1A368
void profile_update(PlayerProfile&,std::uint32_t,const char16_t*,std::uint64_t); //1A3C4
struct ActorSelectionContext {
    business::ActorTable& actors;
    frame_reads::State& frame;
    const frame_results::Outputs& camera;
    ActorState& actor;
    object_task_reset::State& identities;
    identity_task_advance::State& identity_state;
    ActorSelectionState& state;
    PlayerProfile& profile;
};
struct SelectionApi {
    void* user;
    // Original 1DDC4(0,0,0,0,nullptr,0). Required actual sharing owner port,
    // not authentication, a successful substitute or a default no-op.
    void(*reset_sharing)(void*);
};
void count_actor(Actor&,ActorSelectionState&); //338CC
std::uint8_t select_actor_address(Actor&,ActorSelectionContext&); //338FC
std::uint8_t select_actor_identity(Actor&,ActorSelectionContext&); //33928
std::uint8_t select_actor_camera(Actor&,ActorSelectionContext&,std::uint8_t kind); //33978(3),339B4(16)
void select_actor_nearest(Actor&,ActorSelectionContext&); //32D58
// [56396,56570). True reaches 56570; false reaches 56386/6715C.
// The preceding world/geometry guard and following actor preparation are not
// replaced or implied by this function.
bool select_actor(ActorSelectionContext&,const SelectionApi&);
}
