#pragma once
#include "../font_cache/font_cache.hpp"
#include "../draw_commands/draw_commands.hpp"
#include <cstdint>

namespace neptune::geometry {
using Point=draw::Point;
struct Vertex {Point position,uv;std::uint32_t color;};
static_assert(sizeof(Vertex)==20);
// Original mutable geometry globals, with ownership supplied by the runtime.
// The allocator has the same nonreturning failure contract as font::RasterMemory.
struct Buffers {
    Vertex* vertex_base;
    Vertex* vertex_cursor;
    std::uint8_t* vertex_end;
    std::uint32_t* index_base;
    std::uint32_t* index_cursor;
    std::uint8_t* index_end;
    Point white_uv;
    Point* normals;
    std::int32_t normal_capacity;
    std::uint32_t path_count;
    Point* path; // 1440 original entries; no implicit heap ownership.
};
struct TextScratch {
    font::GlyphSlot** glyphs;
    std::int32_t capacity;
    std::uint32_t reserved;
    std::int64_t now,clock_divisor;
};
void reserve(Buffers&,const font::RasterMemory&,std::uint32_t indices,std::uint32_t vertices,Vertex**,std::uint32_t**); // A3954
void quad(Buffers&,const font::RasterMemory&,const Point&,const Point&,const Point&,const Point&,std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t); // A37D8
void solid_quad(Buffers&,const font::RasterMemory&,const Point&,const Point&,std::uint32_t); // A3698
void convex_fill(Buffers&,const font::RasterMemory&,const Point*,std::uint32_t,std::uint32_t); // A0954
void path_append(Buffers&,const Point&); // A32E0
void path_arc(Buffers&,const Point&,float,std::int32_t,std::int32_t,std::int32_t=0); // A2E8C
void path_arc12(Buffers&,const Point&,float,std::int32_t,std::int32_t); // A2E34
void path_rectangle(Buffers&,const Point&,const Point&,float,std::uint16_t); // A330C
void path_fill(Buffers&,const font::RasterMemory&,std::uint32_t); // A32B8
void rectangle(Buffers&,const font::RasterMemory&,const Point&,const Point&,std::uint32_t,float,std::uint16_t); // A1D20
std::uint32_t hsv(float hue,float saturation,float value,std::uint8_t alpha); // B2EB4
std::uint32_t color_lerp(std::uint32_t,std::uint32_t,float); // B300C
float arc_acos(float); // F9010, original SIMD approximation used by A2E8C
// Bytes includes the UTF-16 terminator; zero invokes original wcslen semantics.
// As in the original, zero-length and failed glyphs reuse existing scratch slots.
// The application's original callers must establish their validity.
void text(Buffers&,font::FontCache&,TextScratch&,const Point&,std::uint32_t foreground,std::uint32_t outline,std::uint32_t background,float size,const char16_t*,std::int32_t bytes,std::uint16_t flags); // A2450
}
