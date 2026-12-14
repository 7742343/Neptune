#pragma once
#include <cstdint>

namespace neptune::recovered {
// Factored arithmetic recovered from protected startup gap 1. Inputs are the
// ORIGINAL call context, not addresses of this replacement's local variables.
// Does not imply the purpose of the word or reproduce original object layout.
std::uint32_t startup_process_word_inferred(std::uintptr_t destination_address,
    std::uintptr_t thread_environment_self, std::uintptr_t original_frame_pointer,
    std::uint32_t process_id) noexcept;
}
