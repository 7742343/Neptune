#pragma once
#include <cstdint>
namespace neptune::startup_local::original_build {
// Fixed identity of the software being reconstructed, not the new linker's
// build date. Original PE NT+8 (RVA120): 2026-11-11 16:47:13 UTC+8.
inline constexpr std::uint32_t timestamp=0x6af42b91u;
// Original 10A94 obtains this basename from /api/Download/GetPath and writes
// 291DE8. The offline build replaces that server metadata with this version's
// local identity; it does not copy the running filename to force a match.
// Evidence: original write EC8E43 with supplied version response and a
// different-name response. The downstream task0 predicate is unchanged.
inline constexpr char reference_name[]="Neptune1111D.exe";
}
