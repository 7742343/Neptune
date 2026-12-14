#pragma once
#include <cstdint>

namespace neptune::vmm_discovery {
// Recovered4900 selection predicates, not an invented process enumerator.
// E7498 returns bytes after an unsigned modulo-2^64 shift of the page count.
bool target_flags_match(std::uint32_t flags)noexcept;
bool target_name_match(const char name[16])noexcept;
bool target_working_set_sufficient(std::uint64_t bytes)noexcept;
bool target_image_base_valid(std::uint64_t base)noexcept;
bool target_replaces_previous(std::uint64_t bytes,std::uint64_t previous)noexcept;
}
