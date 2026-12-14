#include "startup_worker_support.hpp"

namespace neptune::recovered {
void worker_failure_exit_inferred(const WorkerSupportEnvironment& env, std::uint8_t& status,
                                 std::int32_t language, const char16_t* const* message_table) {
    // Four identical native exits: 0xC9C8 / 0xC9F4 / 0xCA20 / 0xCA4C.
    status = 0;
    env.show_message(env.context, 1, message_table[language]);
    env.exit_current_thread(env.context, 0);
}

void begin_shutdown_once_inferred(const WorkerSupportEnvironment& env,
                                  std::atomic<std::uint64_t>& flags) {
    const auto before = flags.fetch_or(UINT64_C(1), std::memory_order_seq_cst);
    if ((before & UINT64_C(1)) != 0) {
        env.exit_current_thread(env.context, 0);
        return; // Unreachable under the callback contract.
    }
    const auto thread = env.create_delayed_termination_thread(env.context);
    if (thread != 0) env.close_handle(env.context, thread);
    if (env.close_all_devices) env.close_all_devices(env.context);
    env.shutdown_boundary_10b2b8(env.context, 0);
}

std::uint32_t delayed_termination_inferred(const WorkerSupportEnvironment& env) {
    env.sleep_ms(env.context, 500);
    const auto process = env.current_process(env.context);
    env.terminate_process(env.context, process, 0);
    return 0;
}
} // namespace neptune::recovered
