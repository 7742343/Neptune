#pragma once
#include "bone_reads.hpp"
#include "../peripheral_results/peripheral_results.hpp"
#include "../task_scheduler/task_scheduler.hpp"

namespace neptune::business_read_cycle {
// The two original 14-entry tables (16F3A0 and 16F410). Every entry is
// mandatory. TaskBindings binds all fourteen recovered local task bodies.
using Stage=void(*)(void*);
struct TaskStages {
    void* user;
    std::array<Stage,14> prepare,consume;
    business::ReadTasks begin;
    task_scheduler::Advances advance;
};
struct Cycle {
    business::ReadSchedule& schedule;
    business::FrameEntryView entry;
    business::ActorTable& actors;
    ObjectState& object;
    ActorState& actor_state;
    ConsumeState& consume_state;
    object_task_reset::State& identities;
    frame_reads::State& frame;
    frame_results::Outputs& results;
    frame_followup::State& followup;
    peripheral_reads::State& peripheral;
    peripheral_results::State& peripheral_results;
    peripheral_reads::Buffers key_buffers;
    const peripheral_results::Api& peripheral_api;
    const pointer_transform::Program& decoder;
    BoneContext& bones;
};
// Exact local read segment [54C77,55953), including schedule, both scatter
// passes and finish. The following 55953.. portion of54A28 is NOT replaced by
// this function. All state/ports are live owner references, not a mock backend.
void run(Cycle&,const TaskStages&);
}
