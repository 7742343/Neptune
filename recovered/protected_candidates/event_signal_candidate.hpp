#pragma once
#include <cstdint>
// Sequential candidate for protected RVA 0x1eabc, inferred from bounded VM replay.
// NOT a drop-in replacement: original concurrency/protector/TLS behavior remains unproved.
namespace neptune::recovered {
struct StopSignalStateView {
    volatile std::uint64_t& state_296850;
    volatile std::uint32_t& state_2968a8;
    volatile std::uint8_t& flag_296908;
    std::uintptr_t event_296978;
};
using SetEventCallback = int (*)(std::uintptr_t);
inline int request_stop_signal_sequential_candidate(StopSignalStateView state,
                                                    SetEventCallback set_event) {
    // The captured VM handlers read then overwrite the first two fields.
    const std::uint64_t old64 = state.state_296850;
    state.state_296850 = 1;
    const std::uint32_t old32 = state.state_2968a8;
    state.state_2968a8 = 0;
    (void)old64;
    (void)old32;
    state.flag_296908 = 0;
    return set_event(state.event_296978);
}
}

