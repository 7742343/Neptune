#include "worker_clock.hpp"
namespace neptune::recovered {
WorkerClockBranch select_worker_clock_branch(std::uint64_t now, const SavedTickReader& saved) {
    // Unsigned subtraction preserves the original modulo-2^64 edge behavior.
    if (now - saved.load(saved.context) <= UINT64_C(60000))
        return WorkerClockBranch::routine_1bc28;
    // Do not reuse the first loaded word: two distinct loads were observed.
    if (now - saved.load(saved.context) <= UINT64_C(1200000))
        return WorkerClockBranch::periodic_12118;
    return WorkerClockBranch::shutdown_caa4;
}
}
