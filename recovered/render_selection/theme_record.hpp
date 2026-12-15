#pragma once
#include <cstdint>

namespace neptune::render_selection {
struct ThemeRecord {const char16_t* native;const char16_t* fallback;std::uint32_t colors[6];};
static_assert(sizeof(ThemeRecord)==40);
}
