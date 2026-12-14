#include "process_word.hpp"
namespace neptune::recovered {
std::uint32_t startup_process_word_inferred(std::uintptr_t destination_address,
    std::uintptr_t thread_environment_self, std::uintptr_t original_frame_pointer,
    std::uint32_t process_id) noexcept {
    return static_cast<std::uint32_t>(destination_address)
        ^ static_cast<std::uint32_t>(thread_environment_self)
        ^ static_cast<std::uint32_t>(original_frame_pointer - 0x50U)
        ^ (process_id * UINT32_C(0x9e3779b1));
}
}
