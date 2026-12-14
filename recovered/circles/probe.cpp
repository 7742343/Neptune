#include "circles.hpp"
#include <cstring>
namespace G=neptune::geometry;namespace F=neptune::font;
namespace {float number(std::uint64_t n){std::uint32_t b=static_cast<std::uint32_t>(n);float f;std::memcpy(&f,&b,4);return f;}void fail(void*,const char*){throw 7;}}
extern "C" std::uint64_t shape_probe(unsigned,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,const F::RasterMemory*);
extern "C" __declspec(dllexport) std::uint64_t circle_probe(unsigned mode,std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,const F::RasterMemory* memory){
    if(mode<54)return shape_probe(mode,a,b,c,d,e,memory);
    const auto* inputs=reinterpret_cast<const std::uint8_t*>(e);auto& geometry=**reinterpret_cast<G::Buffers* const*>(inputs+56);auto& lines=**reinterpret_cast<G::LineTextures* const*>(inputs+96);
    const auto& point=*reinterpret_cast<const G::Point*>(a);F::RasterMemory m=*memory;m.fail_fast=fail;
    const float width=*reinterpret_cast<const float*>(inputs+88);const auto segments=*reinterpret_cast<const std::int32_t*>(inputs+72);
    try{switch(mode){
    case 54:G::path_arc_angles(geometry,point,number(b),number(c),number(d),segments);break;
    case 55:G::circle_stroke(geometry,m,lines,point,number(b),static_cast<std::uint32_t>(c),static_cast<std::int32_t>(d),width);break;
    case 56:G::circle_fill(geometry,m,point,number(b),static_cast<std::uint32_t>(c),static_cast<std::int32_t>(d));break;
    case 57:G::regular_polygon_stroke(geometry,m,lines,point,number(b),static_cast<std::uint32_t>(c),static_cast<std::int32_t>(d),width);break;
    case 58:G::regular_polygon_fill(geometry,m,point,number(b),static_cast<std::uint32_t>(c),static_cast<std::int32_t>(d));break;
    default:return ~0ULL;
    }}catch(int){return 0x8000000000000007ULL;}
    return 0;
}
