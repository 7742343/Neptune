#include "position_sharing_init.hpp"
#include <cstring>

// MinGW's ntdll import library provides these exports even where its public
// winternl.h does not declare them. Signature follows the captured call ABI.
extern "C" {
__declspec(dllimport) LONG NTAPI RtlInitializeCriticalSection(CRITICAL_SECTION*);
__declspec(dllimport) void NTAPI RtlInitializeSRWLock(SRWLOCK*);
}

namespace neptune::position_sharing {
namespace {
void* fill(void*, void* destination, int value, std::size_t length) {
    return std::memset(destination, value, length);
}
HANDLE create_event(void*, LPSECURITY_ATTRIBUTES attributes, BOOL manual_reset,
                    BOOL initial_state, LPCWSTR name) {
    return CreateEventW(attributes, manual_reset, initial_state, name);
}
LONG critical_section(void*, CRITICAL_SECTION* section) {
    return RtlInitializeCriticalSection(section);
}
void srw_lock(void*, SRWLOCK* lock) {
    RtlInitializeSRWLock(lock);
}
} // namespace

void initialize_windows(State& state) {
    const InitializationApi api{nullptr, fill, create_event, critical_section, srw_lock};
    initialize(state, api);
}
} // namespace neptune::position_sharing
