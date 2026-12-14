#include "position_sharing_reset.hpp"

namespace neptune::position_sharing {
ResetResult reset_for_missing_actor(State& state) noexcept {
    if(state.ui_source.protocol_mismatch)
        return ResetResult::protocol_mismatch_unchanged;
    if(InterlockedCompareExchange(&state.active_identifier,0,0)!=0)
        return ResetResult::active_producer_requires_teardown;
    state.selected_identifier=0;
    state.selection_committed=0;
    state.selected_since=0;
    state.config.configuration_frozen_inferred=0;
    InterlockedExchange(&state.ui_source.connection_status,0);
    return ResetResult::reset_applied;
}
}
