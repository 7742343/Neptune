#pragma once
#include <cstdint>
namespace neptune::recovered {
// Names deliberately identify observed targets, not guessed network semantics.
enum class WorkerClockBranch : std::uint32_t {
    routine_1bc28 = 0x1BC28,
    periodic_12118 = 0x12118,
    shutdown_caa4 = 0xCAA4
};
struct SavedTickReader {
    void* context;
    std::uint64_t (*load)(void*); // Required; original global RVA 0x291B88.
};
// Recovered clock decision only. The caller supplies one GetTickCount64 result.
// The second load is intentional: another thread may change the saved word.
// No callback, network function, or shutdown target is executed by this helper.
WorkerClockBranch select_worker_clock_branch(std::uint64_t now, const SavedTickReader& saved);
}
