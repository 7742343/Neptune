#pragma once
#include "retained_target.hpp"
namespace neptune::business_read_cycle {
struct RetainedCycleEntry {
    std::int8_t kind;std::array<std::uint8_t,3> retained;
    float screen_x;std::array<std::uint8_t,8> link;
    std::array<float,3> position;std::uint32_t padding;
};
static_assert(sizeof(RetainedCycleEntry)==32&&offsetof(RetainedCycleEntry,position)==16);
struct RetainedCycleState {
    std::array<RetainedCycleEntry,128> entries; //2C7820
    std::int32_t count; //2C8820
};
struct RetainedCycleContext {
    RetainedTargetContext& shared;
    const SelectedProjectionState& selected;
    const ProjectionState& projection;
    const render_metrics::State& metrics;
    business::ActorTable& actors;
    RetainedCycleState& state;
};
void collect_retained_actor(Actor&,RetainedCycleContext&); //3353C
//[635B2,63BE0), including actual actor visitor and stable insertion sort.
void cycle_retained_target(RetainedCycleContext&,const RetainedTargetDecision&,
    RetainedTargetPosition&,float minimum_distance,float screen_fraction);
}
