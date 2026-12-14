#pragma once
#include <cstdint>
namespace neptune::vmm_discovery {
// B268C: actual Win32 local-time conversion followed by the recovered formatter.
// Caller supplies the original >=32-byte output span. As in the binary, the
// Win32 conversion results are not turned into invented error strings.
char* format_startup_time(std::uint64_t,char*);
}
