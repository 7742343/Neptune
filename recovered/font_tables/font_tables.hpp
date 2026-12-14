#pragma once
#include "../startup_core/startup_core.hpp"
#include <cstdint>
namespace neptune::font {
using Header=startup_core::FontHeader;
// Preserve the original BMP codepoint, table preference, status codes and
// partial-output contracts. The backing allocation must cover valid referenced
// tables; this is not an additional untrusted-font sanitization layer.
int glyph_index(const Header&,std::uint16_t,std::uint16_t&); // A8484
int cmap_groups(const Header&,std::uint32_t,std::uint16_t,std::uint16_t&,std::uint32_t); // A683C
int cmap_segments(const Header&,std::uint32_t,std::uint16_t,std::uint16_t&); // A69A8, offset after 6-byte header
int cmap_trimmed(const Header&,std::uint32_t,std::uint16_t,std::uint16_t&); // A6B14, offset after 6-byte header
int horizontal_metrics(const Header&,std::uint16_t,std::uint32_t&,std::int32_t&); // A8944
int glyph_offset(const Header&,std::uint16_t,std::uint32_t&); // A90A4
struct Transform {
    const Header* font;
    double width,height,translate_x,translate_y;
    std::uint32_t flags;
    std::uint32_t padding;
};
static_assert(sizeof(Transform)==0x30 && offsetof(Transform,height)==0x10);
struct VerticalMetrics {float ascender,descender,line_gap;};
int vertical_metrics(const Transform&,VerticalMetrics&); // AA7FC
}
