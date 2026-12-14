#pragma once
#include "notifications.hpp"
#include "../config_defaults/config_storage.hpp"
namespace neptune::notifications {
// Reuse the production Win32 heap allocation/release context and failure policy.
MemoryApi make_win32_memory(config::FileApi&);
}
