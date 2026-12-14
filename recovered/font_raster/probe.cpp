// Test-only C ABI. All loading/execution is restricted to verified EB2.
#include "font_raster.hpp"
#include <cstring>
namespace F=neptune::font;
namespace { void test_fail(void*,const char*){throw 7;} }
extern "C" __declspec(dllexport) std::uint64_t raster_probe(
    unsigned mode,std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,const F::RasterMemory* memory){
    F::RasterMemory m=*memory;m.fail_fast=test_fail;
    try {
        switch(mode){
        case 0:{double x,y;std::memcpy(&x,&a,8);std::memcpy(&y,&b,8);x=F::adjacent_value(x,y);std::uint64_t r;std::memcpy(&r,&x,8);return r;}
        case 1:F::transform_points(static_cast<std::uint32_t>(a),reinterpret_cast<F::Point*>(b),*reinterpret_cast<F::Affine*>(c));return 0;
        case 2:F::clamp_points(static_cast<std::uint32_t>(a),reinterpret_cast<F::Point*>(b),static_cast<std::int32_t>(c),static_cast<std::int32_t>(d));return 0;
        case 3:F::coverage_to_alpha(*reinterpret_cast<F::Surface*>(a),reinterpret_cast<std::uint8_t*>(b));return 0;
        case 4:F::rasterize_edge(*reinterpret_cast<F::Surface*>(a),*reinterpret_cast<F::Point*>(b),*reinterpret_cast<F::Point*>(c));return 0;
        case 5:return F::curve_is_flat(*reinterpret_cast<F::Outline*>(a),*reinterpret_cast<F::Curve*>(b));
        case 6:return F::initialize_outline(*reinterpret_cast<F::RasterContext*>(a),*reinterpret_cast<F::Outline*>(b));
        case 7:return F::read_flags(*reinterpret_cast<F::Header*>(a),*reinterpret_cast<std::uint32_t*>(b),static_cast<std::uint16_t>(c),reinterpret_cast<std::uint8_t*>(d));
        case 8:return F::read_coordinates(*reinterpret_cast<F::Header*>(a),static_cast<std::uint32_t>(b),static_cast<std::uint16_t>(c),reinterpret_cast<std::uint8_t*>(d),reinterpret_cast<F::Point*>(e));
        case 9:return F::append_contour(reinterpret_cast<std::uint8_t*>(a),static_cast<std::uint16_t>(b),static_cast<std::uint16_t>(c),*reinterpret_cast<F::Outline*>(d),m);
        case 10:return F::read_simple(*reinterpret_cast<F::RasterContext*>(a),static_cast<std::uint32_t>(b),static_cast<std::uint32_t>(c),*reinterpret_cast<F::Outline*>(d),m);
        case 11:return F::read_composite(*reinterpret_cast<F::RasterContext*>(a),static_cast<std::uint32_t>(b),static_cast<std::int32_t>(c),*reinterpret_cast<F::Outline*>(d),m);
        case 12:return F::read_glyph(*reinterpret_cast<F::RasterContext*>(a),static_cast<std::uint32_t>(b),static_cast<std::int32_t>(c),*reinterpret_cast<F::Outline*>(d),m);
        case 13:return F::flatten_curve(*reinterpret_cast<F::Curve*>(a),*reinterpret_cast<F::Outline*>(b),m);
        case 14:return F::flatten_curves(*reinterpret_cast<F::Outline*>(a),m);
        case 15:return F::rasterize(*reinterpret_cast<F::RasterContext*>(a),*reinterpret_cast<F::Outline*>(b),*reinterpret_cast<F::Affine*>(c),*reinterpret_cast<F::Bitmap*>(d),m);
        case 16:return F::glyph_bitmap(*reinterpret_cast<F::RasterContext*>(e),*reinterpret_cast<F::Transform*>(a),static_cast<std::uint16_t>(b),*reinterpret_cast<F::Bitmap*>(c),m);
        case 17:F::rasterize_edges(*reinterpret_cast<F::Outline*>(a),*reinterpret_cast<F::Surface*>(b));return 0;
        case 18:F::grow_points(*reinterpret_cast<F::Outline*>(a),m);return 0;
        case 19:F::grow_curves(*reinterpret_cast<F::Outline*>(a),m);return 0;
        case 20:F::grow_edges(*reinterpret_cast<F::Outline*>(a),m);return 0;
        }
    }catch(int){return 0x8000000000000007ULL;}
    return 0xffffffffffffffffULL;
}
