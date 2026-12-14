#pragma once
#include "../font_raster/font_raster.hpp"
#include "../resource_core/resource_core.hpp"
#include <array>
namespace neptune::font {
struct GlyphSlot {
    std::uint16_t codepoint;
    std::uint8_t occupied,ready,normal_uploaded,outline_uploaded,empty,reserved_07;
    std::uint16_t glyph,reserved_0a;
    GlyphMetrics metrics;
    std::array<float,4> normal_uv,outline_uv;
};
struct FontGroup {
    float size;
    std::uint8_t occupied,reserved_05[3];
    GlyphSlot* glyphs;
    std::uint8_t* bitmap;
    std::uint32_t bitmap_capacity,reserved_1c;
    Transform transform;
    VerticalMetrics vertical;
    std::uint32_t reserved_5c;
};
static_assert(sizeof(GlyphSlot)==0x40 && offsetof(GlyphSlot,metrics)==0xc);
static_assert(sizeof(FontGroup)==0x60 && offsetof(FontGroup,transform)==0x20 && offsetof(FontGroup,vertical)==0x50);
// Bind the application's original 512-group table, font context, 1024-pixel
// staging buffer and real atlas. No no-op renderer or cache-only shortcut.
struct FontCache {
    FontGroup* groups;
    RasterContext* font;
    std::uint32_t* staging_rgba;
    RasterMemory memory;
    resource_core::AtlasBackend* atlas;
};
void initialize_group(FontCache&,FontGroup&); // A6C64
FontGroup* find_group(FontCache&,float,bool lookup_only); // A873C
void build_glyph(FontCache&,FontGroup&,GlyphSlot&,std::uint16_t,bool outline); // A6CD8
GlyphSlot* find_glyph(FontCache&,FontGroup&,std::uint32_t,bool outline,bool lookup_only); // A6BC8
float measure_text(FontCache&,float,const char16_t*,std::uint64_t,float*,bool lookup_only); // A2D1C
std::uint64_t measure_multiline(FontCache&,const char16_t*,float,float&); // A8FF4
}
