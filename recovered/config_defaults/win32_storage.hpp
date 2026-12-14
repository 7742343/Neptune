#pragma once
#include "config_storage.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace neptune::config {
struct Win32StorageContext {
    HANDLE heap;
    HKEY registry_root;
    const char* registry_subkey;
    // Original allocator invokes a nonreturning runtime OOM handler (B4724).
    // The caller must bind its actual runtime handler; never silent empty data.
    void (*allocation_failure)(std::size_t);
};
FileApi make_win32_file_api(Win32StorageContext&);
// Only the binary-value helpers are connected. No login cache, account access,
// machine-code generation, auth worker or network operation is started here.
recovered::StartupEnvironment make_win32_config_registry(Win32StorageContext&);
} // namespace neptune::config
