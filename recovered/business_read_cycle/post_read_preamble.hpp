#pragma once
#include "actor_selection.hpp"
#include "object_reads.hpp"
#include "business_hotkeys.hpp"
#include "../object_task_stages/object_task_stages.hpp"
#include "../peripheral_results/peripheral_results.hpp"
namespace neptune::business_read_cycle {
struct PostReadGate {std::uint8_t trigger_controls;}; //54A28 RBP-30, only defined after initial gate
enum class PostReadRoute : std::uint32_t {object_commit=0x55ac5,no_world=0x67124,finalize=0x69458};
struct PostReadPreambleContext {
    frame_reads::State& frame;
    read_tasks::State& tasks;
    ObjectState& object;
    ActorSelectionState& selection;
    identity_task_advance::State& identity;
    const peripheral_results::State& peripheral;
    const object_task_stages::StateView world;
    config::Storage& options;
    BusinessHotkeyState& hotkeys;
    ui::interaction::Keys& keys;
    BusinessHotkeyInputs hotkey_inputs;
    notifications::View notices;
    const notifications::MemoryApi& notice_memory;
};
// [55953,55AC5). Does not imply the skipped continuation branches are recovered.
// The float constants loaded into registers/stack in the original are embodied
// by each recovered downstream expression, not new persistent owners.
PostReadRoute post_read_preamble(PostReadPreambleContext&,PostReadGate&);
}
