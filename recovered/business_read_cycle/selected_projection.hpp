#pragma once
#include "actor_projection.hpp"
namespace neptune::business_read_cycle {
struct SelectedProjectionState {
    std::array<float,3> position,world_position; //2A7AA8/2A7AB8
    float scalar; //2A7AC4
};
// [56570,5660F), requires select_actor()'s true outcome. Visits the actual
// owning table and then rereads the selected owner, as in the original.
void project_selected(business::ActorTable&,frame_reads::State&,ActorProjectionContext&,SelectedProjectionState&);
}
