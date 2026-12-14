#include "win32_process_lookup.hpp"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <cstring>

namespace neptune::recovered {
static_assert(sizeof(void*) == 8, "The recovered ABI is Windows x64");
static_assert(sizeof(PROCESSENTRY32W) == sizeof(ProcessEntry64));
static_assert(offsetof(PROCESSENTRY32W, th32ProcessID) == offsetof(ProcessEntry64, process_id));
static_assert(offsetof(PROCESSENTRY32W, szExeFile) == offsetof(ProcessEntry64, executable_name));
namespace {
std::uint64_t create(void*, std::uint32_t flags, std::uint32_t pid) {
    return reinterpret_cast<std::uintptr_t>(CreateToolhelp32Snapshot(flags, pid));
}
std::int32_t enumerate(std::uint64_t handle, ProcessEntry64* entry, bool first) {
    PROCESSENTRY32W native;
    // memcpy avoids type-aliasing a recovered struct as the SDK struct.
    std::memcpy(&native, entry, sizeof(native));
    const BOOL result = first ? Process32FirstW(reinterpret_cast<HANDLE>(handle), &native)
                              : Process32NextW(reinterpret_cast<HANDLE>(handle), &native);
    std::memcpy(entry, &native, sizeof(native));
    return result;
}
std::int32_t first(void*, std::uint64_t handle, ProcessEntry64* entry) { return enumerate(handle, entry, true); }
std::int32_t next(void*, std::uint64_t handle, ProcessEntry64* entry) { return enumerate(handle, entry, false); }
std::int32_t close(void*, std::uint64_t handle) { return CloseHandle(reinterpret_cast<HANDLE>(handle)); }
}
ProcessLookupEnvironment make_win32_process_lookup_environment() {
    return {nullptr, create, first, next, close};
}
} // namespace neptune::recovered
