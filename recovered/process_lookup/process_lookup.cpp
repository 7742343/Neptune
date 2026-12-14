#include "process_lookup.hpp"

namespace neptune::recovered {
std::uint32_t process_name_hash131_inferred(const std::uint16_t* name) noexcept {
    std::uint32_t hash = 0;
    for (; *name != 0; ++name) {
        hash = hash * UINT32_C(131) + static_cast<std::uint32_t>(*name);
    }
    return hash;
}
std::uint32_t find_process_id_by_name_hash_inferred(std::uint32_t expected_hash,
                                                   const ProcessLookupEnvironment& env) {
    ProcessEntry64 entry{};
    entry.byte_size = sizeof(entry);
    std::uint32_t result = 0;
    const std::uint64_t snapshot = env.create_snapshot(env.context, 2, 0);
    if (snapshot == 0 || snapshot == UINT64_MAX) return 0;
    std::int32_t more = env.first(env.context, snapshot, &entry);
    while (more != 0) {
        if (process_name_hash131_inferred(entry.executable_name.data()) == expected_hash) {
            result = entry.process_id;
            break;
        }
        more = env.next(env.context, snapshot, &entry);
    }
    (void)env.close(env.context, snapshot);
    return result;
}
} // namespace neptune::recovered
