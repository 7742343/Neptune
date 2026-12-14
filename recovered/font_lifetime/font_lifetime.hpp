#pragma once
#include "../font_cache/font_cache.hpp"
namespace neptune::font {
// Original allocation order and partial-initialization status are preserved.
// These functions do not automatically release an earlier owner: A461C does
// that before recreating the font. All allocations use the real caller heap.
int create_raster(RasterContext*&,const std::uint8_t* font_bytes,std::uint32_t byte_size,const RasterMemory&); // AA718
void release_raster(RasterContext*&,const RasterMemory&); // AA594
void create_groups(FontGroup*&,const RasterMemory&); // A87DC
void release_groups(FontGroup*&,const RasterMemory&); // A86AC
// Final owner/test shutdown only, not original A8A04. The original text pointer
// is 2E7F40 and persists across A461C rebuilds; its capacity is at 2D8D5C.
// A8A04 frees the separate 2E7F38 texture-index owner (texture_lifetime.hpp).
void release_text_scratch(GlyphSlot**&,const RasterMemory&);
}
