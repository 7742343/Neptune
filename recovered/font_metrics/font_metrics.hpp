#pragma once
#include "../font_tables/font_tables.hpp"
namespace neptune::font {
struct GlyphBox {std::int32_t left,top,right,bottom;};
struct GlyphMetrics {
    float advance,bearing;
    std::int32_t top,width,height;
};
static_assert(sizeof(GlyphMetrics)==20 && sizeof(GlyphBox)==16);
int glyph_box(const Transform&,std::uint32_t,GlyphBox&); // A8318
int glyph_metrics(const Transform&,std::uint16_t,GlyphMetrics&); // AA60C
}
