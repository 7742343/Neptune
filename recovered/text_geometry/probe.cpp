#include "probe_support.hpp"
using namespace geometry_test;
extern "C" std::uint64_t cache_probe(unsigned,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,const F::RasterMemory*);
extern "C" __declspec(dllexport) std::uint64_t geometry_probe(unsigned mode,std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,const F::RasterMemory* memory){
    if(mode<27)return cache_probe(mode,a,b,c,d,e,memory);
    auto& in=*reinterpret_cast<Inputs*>(e);auto& geometry=*in.geometry;F::RasterMemory m=*memory;m.fail_fast=test_fail;
    auto point=[](std::uint64_t n)->const G::Point&{return *reinterpret_cast<const G::Point*>(n);};
    try{switch(mode){
    case 27:G::reserve(geometry,m,static_cast<std::uint32_t>(a),static_cast<std::uint32_t>(b),reinterpret_cast<G::Vertex**>(c),reinterpret_cast<std::uint32_t**>(d));break;
    case 28:G::quad(geometry,m,point(a),point(b),point(c),point(d),in.colors[0],in.colors[1],in.colors[2],in.colors[3]);break;
    case 29:G::solid_quad(geometry,m,point(a),point(b),static_cast<std::uint32_t>(c));break;
    case 30:G::convex_fill(geometry,m,reinterpret_cast<const G::Point*>(a),static_cast<std::uint32_t>(b),static_cast<std::uint32_t>(c));break;
    case 31:G::path_append(geometry,point(a));break;
    case 32:G::path_arc(geometry,point(a),as_float(b),static_cast<std::int32_t>(c),static_cast<std::int32_t>(d),static_cast<std::int32_t>(in.colors[0]));break;
    case 33:G::path_arc12(geometry,point(a),as_float(b),static_cast<std::int32_t>(c),static_cast<std::int32_t>(d));break;
    case 34:G::path_rectangle(geometry,point(a),point(b),as_float(c),static_cast<std::uint16_t>(d));break;
    case 35:G::path_fill(geometry,m,static_cast<std::uint32_t>(a));break;
    case 36:G::rectangle(geometry,m,point(a),point(b),static_cast<std::uint32_t>(c),as_float(d),in.flags);break;
    case 37:return G::hsv(as_float(a),as_float(b),as_float(c),static_cast<std::uint8_t>(d));
    case 38:return G::color_lerp(static_cast<std::uint32_t>(a),static_cast<std::uint32_t>(b),as_float(c));
    case 39:{Atlas atlas(in);F::FontCache cache{in.groups,in.font,in.staging,m,&atlas};G::text(geometry,cache,*in.scratch,point(a),in.colors[0],in.colors[1],in.colors[2],as_float(d),reinterpret_cast<const char16_t*>(b),static_cast<std::int32_t>(c),in.flags);break;}
    case 40:{const float result=G::arc_acos(as_float(a));std::uint32_t bits;std::memcpy(&bits,&result,4);return bits;}
    default:return ~0ULL;
    }}catch(int){return 0x8000000000000007ULL;}
    return 0;
}
