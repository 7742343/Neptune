#pragma once
#include "process_lookup.hpp"
namespace neptune::recovered {
// Real Win32 API adapter; no fabricated process entries or success values.
ProcessLookupEnvironment make_win32_process_lookup_environment();
}
