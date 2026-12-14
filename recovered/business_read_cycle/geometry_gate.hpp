#pragma once
#include "geometry_publication.hpp"
#include "actor_selection.hpp"
#include "projection_update.hpp"
#include "../object_task_stages/object_task_stages.hpp"
namespace neptune::business_read_cycle {
struct GeometryGateContext {
    frame_reads::State& frame;
    read_tasks::State& tasks;
    const object_task_stages::StateView world;
    const config::Storage& options;
    const frame_results::Outputs& camera;
    const ProjectionDerived& derived;
    PlayerProfile& profile;
    ActorSelectionState& selection;
    geometry::PublicationContext& geometry;
    const SelectionApi& sharing;
};
// [56236,56396). True continues at 56396; false reaches 6715C. The caller
// already performed 319C/3E78. Uses real 28588 and the shared profile/selection.
bool geometry_gate(GeometryGateContext&);
}
