#include "win32_environment.hpp"
namespace neptune::recovered {
namespace {
const char* subkey(RegistryArea area) {
    return area == RegistryArea::neptune ? "SOFTWARE\\Neptune" : "SOFTWARE\\Microsoft";
}
std::uint32_t attributes(void*, const char* path) { return GetFileAttributesA(path); }
std::int32_t get_binary(void*, RegistryArea area, const char* name, void* data, std::uint32_t* size) {
    DWORD count = *size;
    const auto result = RegGetValueA(HKEY_LOCAL_MACHINE, subkey(area), name, RRF_RT_REG_BINARY, nullptr, data, &count);
    *size = count;
    return result;
}
std::int32_t set_binary(void*, RegistryArea area, const char* name, const void* data, std::uint32_t size) {
    return RegSetKeyValueA(HKEY_LOCAL_MACHINE, subkey(area), name, REG_BINARY, data, size);
}
std::int32_t delete_value(void*, RegistryArea area, const char* name) {
    return RegDeleteKeyValueA(HKEY_LOCAL_MACHINE, subkey(area), name);
}
std::uintptr_t create_thread(void* context) {
    const auto& ctx = *static_cast<Win32StartupContext*>(context);
    return reinterpret_cast<std::uintptr_t>(CreateThread(nullptr, 0, ctx.background_worker, nullptr, 0, nullptr));
}
void close_thread(void*, std::uintptr_t handle) { CloseHandle(reinterpret_cast<HANDLE>(handle)); }
}
StartupEnvironment make_win32_startup_environment(Win32StartupContext& context) {
    return {&context, attributes, get_binary, set_binary, delete_value, create_thread, close_thread};
}
}
