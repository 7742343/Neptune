#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "startup_worker_support.hpp"

namespace neptune::recovered {
// Stable process-lifetime owner for CAA4/CB08. The caller shares the original
// shutdown flags with its other threads. Copying/moving would invalidate the
// CreateThread context, so neither operation is allowed.
class Win32ShutdownOwner {
public:
    explicit Win32ShutdownOwner(std::atomic<std::uint64_t>& flags) noexcept;
    Win32ShutdownOwner(const Win32ShutdownOwner&) = delete;
    Win32ShutdownOwner& operator=(const Win32ShutdownOwner&) = delete;
    [[noreturn]] void begin();
    // CB08 returns zero only if the actual TerminateProcess call returns.
    std::uint32_t delayed_termination();
    static void begin_callback(void*);
private:
    std::atomic<std::uint64_t>& flags_;
    WorkerSupportEnvironment environment_;
    static DWORD WINAPI delayed_thread(void*);
    static void exit_thread(void*,std::uint32_t);
    static std::uintptr_t create_delayed_thread(void*);
    static void close_handle(void*,std::uintptr_t);
    static void close_devices(void*);
    static void exit_process(void*,std::uint32_t);
    static void sleep(void*,std::uint32_t);
    static std::uintptr_t current_process(void*);
    static void terminate_process(void*,std::uintptr_t,std::uint32_t);
};
}
