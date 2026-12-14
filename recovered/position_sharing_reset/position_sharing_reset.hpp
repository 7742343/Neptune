#pragma once
#include "../position_sharing_init/position_sharing_init.hpp"

namespace neptune::position_sharing {
enum class ResetResult : std::uint32_t {
    reset_applied=0,
    protocol_mismatch_unchanged=1,
    active_producer_requires_teardown=2
};
// Exact original 1DDC4(0,0,0,0,nullptr,0) local/no-active-producer path.
// The offline owner never starts the original TCP producer; an unexpected
// active identifier is explicitly reported before protected 1EABC would run.
// It is not silently treated as a successful reset or a fake disconnected state.
ResetResult reset_for_missing_actor(State&) noexcept;
}
