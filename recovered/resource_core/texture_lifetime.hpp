#pragma once
#include "resource_core.hpp"
#include "../font_raster/font_raster.hpp"
namespace neptune::resource_core {
// Original 2E7F38 is the 1024-entry texture index, not TextScratch::glyphs.
void create_texture_slots(TextureSlot*&,const font::RasterMemory&); // A8A8C
void release_texture_slots(TextureSlot*&,const font::RasterMemory&); // A8A04
}
