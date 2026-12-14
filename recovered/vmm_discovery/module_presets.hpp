#pragma once
#include "shared_data.hpp"
#include <cstddef>
#include <cstdint>

namespace neptune::vmm_discovery {
// Exact 12-byte data row, not an embedded executable or instruction stream.
struct ModulePreset {
    std::uint32_t timestamp;
    std::uint32_t offset;
    std::uint8_t session_relative;
    std::uint8_t flag9;
    std::uint16_t reserved;
};
static_assert(sizeof(ModulePreset)==12);
static_assert(offsetof(ModulePreset,session_relative)==8);
extern const ModulePreset win32kbase_presets[754]; // image RVA 1EE910
extern const ModulePreset win32kfull_presets[613]; // image RVA 1F0C70

// Complete E75F8: original API read, PE signature/range test and first-match lookup.
// No extra MZ test or exact-count requirement; the original supplies count=null.
std::uint32_t module_preset_offset(const Memory&,std::uint64_t module_base,
    const ModulePreset*,std::uint32_t count,std::uint8_t& session_relative,
    std::uint8_t& flag9,std::uint32_t& unknown_timestamp);

using ProcessInformation=std::int32_t(*)(memory::Handle,std::uint32_t,void*,std::uint64_t*);
// Complete E7B10; real VMMDLL_ProcessGetInformation, structure v7, 448 bytes.
bool process_matches_eprocess(memory::Handle,std::uint32_t,std::uint64_t expected,
    ProcessInformation);
}
