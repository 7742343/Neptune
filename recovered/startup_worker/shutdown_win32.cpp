#include "shutdown_win32.hpp"
#include "../vmm_runtime/vmm_runtime.hpp"
#include <intrin.h>

extern "C" __declspec(dllimport) void NTAPI RtlExitUserThread(LONG);

namespace neptune::recovered {
Win32ShutdownOwner::Win32ShutdownOwner(std::atomic<std::uint64_t>& flags) noexcept
    :flags_(flags),environment_{this,nullptr,exit_thread,create_delayed_thread,
        close_handle,close_devices,exit_process,sleep,current_process,terminate_process} {}

void Win32ShutdownOwner::exit_thread(void*,std::uint32_t code) {
    RtlExitUserThread(static_cast<LONG>(code));
}
std::uintptr_t Win32ShutdownOwner::create_delayed_thread(void* owner) {
    // B2308 uses a local thread-id even when its caller does not request one.
    DWORD thread_id=0;
    return reinterpret_cast<std::uintptr_t>(
        CreateThread(nullptr,0,delayed_thread,owner,0,&thread_id));
}
void Win32ShutdownOwner::close_handle(void*,std::uintptr_t value) {
    CloseHandle(reinterpret_cast<HANDLE>(value));
}
void Win32ShutdownOwner::close_devices(void*) {
    // CAA4 checks the actual optional slot, not overall DMA readiness. Keep
    // this valid even when library initialization stopped part-way through.
    const auto close=vmm_runtime::exports().get<vmm_runtime::CloseAll>(
        vmm_runtime::Export::VMMDLL_CloseAll);
    if(close) close();
}
void Win32ShutdownOwner::exit_process(void*,std::uint32_t code) {
    // 10B2B8 reaches KERNEL32!ExitProcess/FatalExit after protector-private
    // housekeeping. The reconstructed native program owns no protector lists.
    // Evidence is explicitly the empty-list input domain, not a live heap replay.
    ExitProcess(code);
}
void Win32ShutdownOwner::sleep(void*,std::uint32_t ms) { Sleep(ms); }
std::uintptr_t Win32ShutdownOwner::current_process(void*) {
    return reinterpret_cast<std::uintptr_t>(GetCurrentProcess());
}
void Win32ShutdownOwner::terminate_process(void*,std::uintptr_t process,std::uint32_t code) {
    TerminateProcess(reinterpret_cast<HANDLE>(process),code);
}
DWORD WINAPI Win32ShutdownOwner::delayed_thread(void* owner) {
    return static_cast<Win32ShutdownOwner*>(owner)->delayed_termination();
}
std::uint32_t Win32ShutdownOwner::delayed_termination() {
    return delayed_termination_inferred(environment_);
}
[[noreturn]] void Win32ShutdownOwner::begin() {
    begin_shutdown_once_inferred(environment_,flags_);
    // Both real terminal callbacks are nonreturning. Preserve the original
    // CAA4 INT3 if that contract is broken rather than reporting success.
    __debugbreak();
#if defined(_MSC_VER)
    __assume(0);
#else
    __builtin_unreachable();
#endif
}
void Win32ShutdownOwner::begin_callback(void* owner) {
    static_cast<Win32ShutdownOwner*>(owner)->begin();
}
}
