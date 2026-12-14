#include "ui_render.hpp"
#if defined(_MSC_VER)
#include <intrin.h>
#endif
namespace neptune::ui {
namespace {
void rectangle(void* p,const Point* lo,const Point* hi,std::uint32_t color,float radius,std::uint16_t flags){auto& b=*static_cast<GeometryBinding*>(p);geometry::rectangle(*b.buffers,b.cache->memory,*lo,*hi,color,radius,flags);}
void outline(void* p,const Point* lo,const Point* hi,std::uint32_t color,float radius,std::uint16_t flags,float thickness){auto& b=*static_cast<GeometryBinding*>(p);geometry::rectangle_stroke(*b.buffers,b.cache->memory,*b.lines,*lo,*hi,color,radius,flags,thickness);}
void circle(void* p,const Point* center,float radius,std::uint32_t color,std::int32_t segments){auto& b=*static_cast<GeometryBinding*>(p);geometry::circle_fill(*b.buffers,b.cache->memory,*center,radius,color,segments);}
void text(void* p,const Point* at,std::uint32_t color,float size,const char16_t* label,std::uint16_t flags){auto& b=*static_cast<GeometryBinding*>(p);geometry::text(*b.buffers,*b.cache,*b.scratch,*at,color,0,0,size,label,0,flags);}
void text_n(void* p,const Point* at,std::uint32_t color,float size,const char16_t* label,std::int32_t bytes,std::uint16_t flags){auto& b=*static_cast<GeometryBinding*>(p);geometry::text(*b.buffers,*b.cache,*b.scratch,*at,color,0,0,size,label,bytes,flags);}
float measure(void* p,float size,const char16_t* label,std::uint64_t units){auto& b=*static_cast<GeometryBinding*>(p);return font::measure_text(*b.cache,size,label,units,nullptr,false);}
float height(void* p,float size){auto& b=*static_cast<GeometryBinding*>(p);return font::find_group(*b.cache,size,false)->vertical.ascender;}
[[noreturn]] void fail_fast(void*,std::uint32_t code){
#if defined(_MSC_VER)
    __fastfail(code);
#else
    __asm__ volatile("int $0x29"::"c"(code));__builtin_unreachable();
#endif
}
void circle_outline(void* p,const Point* center,float radius,std::uint32_t color,std::int32_t segments,float thickness){auto& b=*static_cast<GeometryBinding*>(p);geometry::circle_stroke(*b.buffers,b.cache->memory,*b.lines,*center,radius,color,segments,thickness);}
void line(void* p,const Point* lo,const Point* hi,std::uint32_t color,float thickness){auto& b=*static_cast<GeometryBinding*>(p);geometry::line(*b.buffers,b.cache->memory,*b.lines,*lo,*hi,color,thickness);}
void triangle(void* p,const Point* points,std::uint32_t color){auto& b=*static_cast<GeometryBinding*>(p);geometry::triangle_fill(*b.buffers,b.cache->memory,points,color);}
void quad(void* p,const Point* points,std::uint32_t color){auto& b=*static_cast<GeometryBinding*>(p);geometry::quad_fill(*b.buffers,b.cache->memory,points,color);}
}
Drawing geometry_drawing(GeometryBinding& binding) noexcept{return {&binding,rectangle,outline,circle,text,text_n,measure,height,fail_fast,circle_outline,line,triangle,quad};}
}
