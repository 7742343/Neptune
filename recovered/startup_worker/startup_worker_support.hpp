#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace neptune::recovered {
// Inferred organization of the common native exits, NOT the protected worker body.
struct WorkerSupportEnvironment {
    void* context;
    void (*show_message)(void*, std::uint8_t, const char16_t*);
    void (*exit_current_thread)(void*, std::uint32_t); // Terminal callback; must not return.
    std::uintptr_t (*create_delayed_termination_thread)(void*);
    void (*close_handle)(void*, std::uintptr_t);
    void (*close_all_devices)(void*); // Optional original indirect slot RVA 0x5EB278.
    void (*shutdown_boundary_10b2b8)(void*, std::uint32_t); // Process exit; see shutdown_win32 and sampled empty-protector-list evidence.
    void (*sleep_ms)(void*, std::uint32_t);
    std::uintptr_t (*current_process)(void*);
    void (*terminate_process)(void*, std::uintptr_t, std::uint32_t);
};
// Domain: language is a valid index into message_table; terminal callbacks do not return.
// The test harness throws at terminal callbacks, preserving the observed call boundary.
void worker_failure_exit_inferred(const WorkerSupportEnvironment&, std::uint8_t& status,
                                 std::int32_t language, const char16_t* const* message_table);
// Native RVA 0xCAA4. The real Win32 owner is supplied by shutdown_win32.hpp.
void begin_shutdown_once_inferred(const WorkerSupportEnvironment&, std::atomic<std::uint64_t>& flags);
// Native RVA 0xCB08; this function returns zero if TerminateProcess returns.
std::uint32_t delayed_termination_inferred(const WorkerSupportEnvironment&);
} // namespace neptune::recovered
