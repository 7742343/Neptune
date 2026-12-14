#pragma once
#include "startup_environment.hpp"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace neptune::recovered {
struct Win32StartupContext {
    LPTHREAD_START_ROUTINE background_worker;
};
// Real OS adapter, no fixed-success stubs. The original worker implementation
// is an explicit unresolved dependency, not replaced by an empty thread.
StartupEnvironment make_win32_startup_environment(Win32StartupContext&);
}
