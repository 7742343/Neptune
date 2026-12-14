#pragma once
#include "../font_metrics/font_metrics.hpp"
#include <cstddef>
#include <cstdint>
namespace neptune::font {
struct Point { double x,y; };
struct Curve { std::uint16_t first,last,control; };
struct Edge { std::uint16_t first,last; };
struct Coverage { double area,step; };
struct RasterContext {
    Header header;
    Point* points;
    Curve* curves;
    Edge* edges;
    Coverage* coverage;
    std::uint16_t point_capacity,curve_capacity,edge_capacity,reserved_56;
    std::uint32_t coverage_capacity,reserved_5c;
    std::uint8_t* scratch;
};
struct Outline {
    RasterContext* owner;
    Point* points;
    Curve* curves;
    Edge* edges;
    std::uint16_t point_count,point_capacity,curve_count,curve_capacity,edge_count,edge_capacity;
    std::uint32_t padding;
};
struct Surface { Coverage* data;std::int32_t width,height; };
struct Bitmap { std::uint8_t* data;std::int32_t width,height; };
struct Affine { double xx,xy,yx,yy,tx,ty; };
// Explicit runtime allocation/fail-fast boundary, not a successful empty backend.
// allocate must implement the application's non-returning allocation-failure policy.
struct RasterMemory {
    void* user;
    void* (*allocate)(void*,std::size_t);
    void (*release)(void*,void*);
    void (*fail_fast)(void*,const char*);
};
static_assert(sizeof(RasterContext)==0x68 && offsetof(RasterContext,scratch)==0x60);
static_assert(sizeof(Outline)==0x30 && offsetof(Outline,point_count)==0x20);
static_assert(sizeof(Point)==16 && sizeof(Curve)==6 && sizeof(Edge)==4);
double adjacent_value(double,double);                                      // AD4AC
void transform_points(std::uint32_t,Point*,const Affine&);                    // AB334
void clamp_points(std::uint32_t,Point*,std::int32_t,std::int32_t);             // A677C
void coverage_to_alpha(const Surface&,std::uint8_t*);                        // AA418
void rasterize_edge(const Surface&,const Point&,const Point&);               // A7C78
void rasterize_edges(const Outline&,const Surface&);                        // A8018
bool curve_is_flat(const Outline&,const Curve&);                            // A8F80
int initialize_outline(RasterContext&,Outline&);                            // A8F20
void grow_points(Outline&,const RasterMemory&);                             // A88DC
void grow_curves(Outline&,const RasterMemory&);                             // A8808
void grow_edges(Outline&,const RasterMemory&);                              // A8874
int read_flags(const Header&,std::uint32_t&,std::uint16_t,std::uint8_t*);    // AAA24
int read_coordinates(const Header&,std::uint32_t,std::uint16_t,const std::uint8_t*,Point*); // AACDC
int append_contour(const std::uint8_t*,std::uint16_t,std::uint16_t,Outline&,const RasterMemory&); // A791C
int read_simple(RasterContext&,std::uint32_t,std::uint32_t,Outline&,const RasterMemory&); // AAABC
int read_composite(RasterContext&,std::uint32_t,std::int32_t,Outline&,const RasterMemory&); // A7420
int read_glyph(RasterContext&,std::uint32_t,std::int32_t,Outline&,const RasterMemory&); // A7C28
int flatten_curve(Curve&,Outline&,const RasterMemory&);                      // AB09C
int flatten_curves(Outline&,const RasterMemory&);                           // AB2C8
int rasterize(RasterContext&,Outline&,const Affine&,const Bitmap&,const RasterMemory&); // AA488
int glyph_bitmap(RasterContext&,const Transform&,std::uint16_t,const Bitmap&,const RasterMemory&); // AA8D4
}
