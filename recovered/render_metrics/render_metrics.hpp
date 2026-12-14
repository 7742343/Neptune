#pragma once
#include "../font_cache/font_cache.hpp"
#include <array>
#include <cstdint>
namespace neptune::render_metrics {
struct Rectangle {std::int32_t left,top,right,bottom;};
// Original 2E8E68..2E8EA0. Font sizes and line heights are distinct values.
struct State {
    float width,height,half_width,half_height,height_scale,ui_scale;
    std::array<float,4> font_sizes,line_heights;
};
static_assert(sizeof(State)==56 && offsetof(State,font_sizes)==24 && offsetof(State,line_heights)==40);
// A4B64..A4C5A: 32-bit wrapped RECT subtraction, original single-precision
// scale and ROUNDPS ceiling. Does not touch the four existing line heights.
void dimensions(State&,const Rectangle&);
// A4C72..A4CFC: real font-group lookup/creation, then ascender ceiling.
// Raster context and the 512-entry group owner must already be initialized.
void font_heights(State&,font::FontCache&);
}
