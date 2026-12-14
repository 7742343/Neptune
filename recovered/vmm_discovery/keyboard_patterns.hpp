#pragma once
#include <cstdint>
namespace neptune::vmm_discovery {
struct KeyboardPattern {std::uint8_t length;std::uint64_t mask;std::uint8_t bytes[45];};
extern const KeyboardPattern legacy_keyboard_patterns[30];
extern const KeyboardPattern session_base_patterns[15];
extern const KeyboardPattern session_full_patterns[9];
// Literal signature data only. No bytes in these tables are executed.
const std::uint8_t* find_keyboard_pattern(const std::uint8_t*,std::uint32_t,const KeyboardPattern&);
}
