#pragma once
#include "frame_tail.hpp"
#include "../text_format/text_format.hpp"
#include "../draw_commands/formatted_text.hpp"
#include "../ui_interaction/palette.hpp"
#include <bit>
#include <cstring>
#include <initializer_list>
#include <smmintrin.h>
namespace neptune::frame_tail::detail {
template<class T,class O>T at(const O& o,std::size_t p){T x;std::memcpy(&x,reinterpret_cast<const std::uint8_t*>(&o)+p,sizeof(x));return x;}
template<class T,class O>void put(O& o,std::size_t p,T x){std::memcpy(reinterpret_cast<std::uint8_t*>(&o)+p,&x,sizeof(x));}
template<class T>T option(const Context& c,std::uint32_t r){return at<T>(c.configuration.storage.values,r-0x2a60e0);}
inline float add(float x,float y){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(x),_mm_set_ss(y)));}
inline float sub(float x,float y){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(x),_mm_set_ss(y)));}
inline float mul(float x,float y){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(x),_mm_set_ss(y)));}
inline float div(float x,float y){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(x),_mm_set_ss(y)));}
inline float cvt(std::int32_t x){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),x));}
inline float ceil(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),10));}
inline float floor(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),9));}
inline float round(float x){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(x),8));}
inline float minimum(float x,float y){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(x),_mm_set_ss(y)));}
inline std::int32_t integer(float x){return _mm_cvttss_si32(_mm_set_ss(x));}
inline std::uint64_t ptr(const void* p){return reinterpret_cast<std::uintptr_t>(p);}
inline std::uint64_t real(float x){return std::bit_cast<std::uint64_t>(double(x));}
inline std::int32_t si(std::uint32_t x){return std::bit_cast<std::int32_t>(x);}
inline float bits(std::uint32_t x){return std::bit_cast<float>(x);}
inline void text(Context& c,Point p,std::uint32_t color,std::uint32_t background,std::uint32_t third,float size,std::uint16_t flags,const char16_t* fmt,std::initializer_list<std::uint64_t> args={}){draw::formatted_text(c.draw.writer,p,color,background,third,size,flags,fmt,args.begin());}
inline std::int32_t mapped(const Context& c,std::int32_t n){if(!c.tasks.object.pending||n<1||n>si(c.tasks.object.count))return 0;return si(c.world.retained[static_cast<std::size_t>(n-1)]);}
inline std::int32_t team(const Context& c,std::int32_t n){const auto m=mapped(c,n);return m>0?m:(n<0?0:n);}
}

