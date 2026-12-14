#pragma once
#include "../primary_task_reset/primary_task_reset.hpp"

namespace neptune::primary_task_advance {
struct State {
    std::uint64_t previous_world,previous_root,previous_list; // 2A7918/20/28
    std::uint64_t last_success; // 2A75D8
    std::uint8_t initialized,compatible,path_warning; // 2A7930/31,287682
    const char* runtime_directory; // 28F010, original startup directory
    const char* executable_basename; // 28EFF8
    const char* reference_name; // 291DE8, may be null
    std::uint32_t process_timestamp,build_timestamp; // 28F074, PE header 120
    const std::uint32_t* process_timestamp_source=nullptr;
    std::uint32_t target_timestamp()const noexcept{return process_timestamp_source?*process_timestamp_source:process_timestamp;}
};
// Exact original build/name guard is retained. Original reference_name is
// update-manifest metadata produced by10A94; offline startup supplies this
// recovered version's fixed local identity, not a synthesized true result.
// String pointers except reference_name are valid, zero-terminated startup data.
bool compatible_build(const State&);
bool expected_runtime_directory(const char*);
// now is a live reference: allocator callbacks may mutate shared state.
// Memory/reset behavior is the verified local policy (no remote rank thread).
bool advance(State&,primary_task_reset::Owners&,const primary_task_reset::Memory&,
             const std::uint64_t& now,std::uint8_t& retain); // full local 4C5C8
}
