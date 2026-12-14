#pragma once
#include "../shapes/shapes.hpp"
namespace neptune::geometry {
void path_arc_angles(Buffers&,const Point& center,float radius,float start_angle,float end_angle,std::int32_t segments); // A316C
void circle_stroke(Buffers&,const font::RasterMemory&,const LineTextures&,const Point&,float radius,std::uint32_t color,std::int32_t segments,float thickness); // A0804
void circle_fill(Buffers&,const font::RasterMemory&,const Point&,float radius,std::uint32_t color,std::int32_t segments); // A08B0
void regular_polygon_stroke(Buffers&,const font::RasterMemory&,const LineTextures&,const Point&,float radius,std::uint32_t color,std::int32_t sides,float thickness); // A1118
void regular_polygon_fill(Buffers&,const font::RasterMemory&,const Point&,float radius,std::uint32_t color,std::int32_t sides); // A1178
}
