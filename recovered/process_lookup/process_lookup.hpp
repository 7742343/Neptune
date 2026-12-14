#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace neptune::recovered {
// Explicit Windows x64 PROCESSENTRY32W storage. Inferred wrapper names only.
struct alignas(8) ProcessEntry64 {
    std::uint32_t byte_size;
    std::uint32_t usage_count;
    std::uint32_t process_id;
    std::uint32_t alignment_padding;
    std::uint64_t default_heap_id;
    std::uint32_t module_id;
    std::uint32_t thread_count;
    std::uint32_t parent_process_id;
    std::int32_t base_priority;
    std::uint32_t flags;
    std::array<std::uint16_t, 260> executable_name;
    std::uint32_t trailing_padding;
};
static_assert(sizeof(ProcessEntry64) == 0x238);
static_assert(offsetof(ProcessEntry64, process_id) == 8);
static_assert(offsetof(ProcessEntry64, executable_name) == 0x2c);

struct ProcessLookupEnvironment {
    void* context;
    std::uint64_t (*create_snapshot)(void*, std::uint32_t flags, std::uint32_t pid);
    std::int32_t (*first)(void*, std::uint64_t handle, ProcessEntry64*);
    std::int32_t (*next)(void*, std::uint64_t handle, ProcessEntry64*);
    std::int32_t (*close)(void*, std::uint64_t handle);
};
// NUL-terminated unsigned UTF-16 units; no normalization or case folding.
// Unlike the neighboring PID predicate, hash zero is NOT a wildcard here.
std::uint32_t process_name_hash131_inferred(const std::uint16_t*) noexcept;
// Native RVA [0xB5288,0xB5333). Returns the first matching PID or zero.
// Callback-produced successful names must have NUL within the 260-unit array.
std::uint32_t find_process_id_by_name_hash_inferred(std::uint32_t expected_hash,
                                                   const ProcessLookupEnvironment&);
} // namespace neptune::recovered
