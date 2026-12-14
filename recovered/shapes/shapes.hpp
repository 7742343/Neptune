#pragma once
#include "../text_geometry/text_geometry.hpp"

namespace neptune::geometry {
struct LineTextures { Point uv[31][2]; };
static_assert(sizeof(LineTextures)==496);
// 7EDA8: caller supplies the shared 1024-pixel staging buffer and real atlas.
void initialize_line_textures(Buffers&,LineTextures&,std::uint32_t* staging,resource_core::AtlasBackend&);
void arbitrary_quad(Buffers&,const font::RasterMemory&,const Point* four_positions,const Point* four_uv,std::uint32_t color); // A3564
void map_uv(Buffers&,std::uint32_t last_vertices,const Point& lo,const Point& hi,const Point& uvlo,const Point& uvhi,bool clamp); // A4454
void image_rectangle(Buffers&,const font::RasterMemory&,const Point& lo,const Point& hi,const Point& uvlo,const Point& uvhi,std::uint32_t color,float radius,std::uint16_t flags); // A0C60
void quad_fill(Buffers&,const font::RasterMemory&,const Point* four_points,std::uint32_t color); // A1C5C
void triangle_fill(Buffers&,const font::RasterMemory&,const Point* three_points,std::uint32_t color); // A2C40
// Count is the number of indices, in original groups of three; zero-coordinate
// bit pairs and edges shorter than 1.5 pixels are filtered by the original.
void triangle_edges(Buffers&,const font::RasterMemory&,const Point*,const std::uint32_t*,std::uint32_t index_count,std::uint32_t color,float thickness); // A0E18
void polyline(Buffers&,const font::RasterMemory&,const LineTextures&,const Point*,std::int32_t count,std::uint32_t color,std::uint16_t flags,float thickness); // A11C4
void path_stroke(Buffers&,const font::RasterMemory&,const LineTextures&,std::uint32_t color,std::uint16_t flags,float thickness); // A3530
void line(Buffers&,const font::RasterMemory&,const LineTextures&,const Point&,const Point&,std::uint32_t color,float thickness); // A0D88
void quad_stroke(Buffers&,const font::RasterMemory&,const LineTextures&,const Point* four_points,std::uint32_t color,float thickness); // A1C04
void triangle_stroke(Buffers&,const font::RasterMemory&,const LineTextures&,const Point* three_points,std::uint32_t color,float thickness); // A2BF0
void rectangle_stroke(Buffers&,const font::RasterMemory&,const LineTextures&,const Point& lo,const Point& hi,std::uint32_t color,float radius,std::uint16_t flags,float thickness); // A1CAC
}
