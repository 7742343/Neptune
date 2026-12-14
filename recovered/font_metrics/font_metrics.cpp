#include "font_metrics.hpp"
#include <cstring>
#include <immintrin.h>
namespace neptune::font {
namespace {
std::int16_t be_signed(const Header& h,std::uint32_t offset){const auto* p=h.data+offset;const auto raw=static_cast<std::uint16_t>((std::uint32_t(p[0])<<8)|p[1]);std::int16_t value;std::memcpy(&value,&raw,2);return value;}
std::int32_t signed32(std::uint32_t bits){std::int32_t value;std::memcpy(&value,&bits,4);return value;}
std::int32_t down(double v){return _mm_cvttsd_si32(_mm_round_pd(_mm_set_sd(v),9));}
std::int32_t up(double v){return _mm_cvttsd_si32(_mm_round_pd(_mm_set_sd(v),10));}
}
int glyph_box(const Transform& t,std::uint32_t offset,GlyphBox& out){
    const auto& h=*t.font;if(offset+10u>h.byte_size)return -1;
    out.left=be_signed(h,offset+2u);out.top=be_signed(h,offset+4u);out.right=be_signed(h,offset+6u);out.bottom=be_signed(h,offset+8u);
    if(out.left>=out.right || out.top>=out.bottom)return -1;
    const double sx=t.width/static_cast<double>(h.units_per_em),sy=t.height/static_cast<double>(h.units_per_em);
    out.left=down(static_cast<double>(out.left)*sx+t.translate_x);
    out.top=down(static_cast<double>(out.top)*sy+t.translate_y);
    out.right=up(static_cast<double>(out.right)*sx+t.translate_x);
    out.bottom=up(static_cast<double>(out.bottom)*sy+t.translate_y);
    return 0;
}
int glyph_metrics(const Transform& t,std::uint16_t glyph,GlyphMetrics& out){
    const auto& h=*t.font;const double scale=t.width/static_cast<double>(h.units_per_em);out={0,0,0,0,0};
    std::uint32_t advance;std::int32_t bearing;
    if(horizontal_metrics(h,glyph,advance,bearing)<0)return -1;
    out.advance=static_cast<float>(static_cast<double>(advance)*scale);
    out.bearing=static_cast<float>(static_cast<double>(bearing)*scale+t.translate_x);
    std::uint32_t offset;
    if(glyph_offset(h,glyph,offset)<0)return -1;
    if(offset){
        GlyphBox box;
        if(glyph_box(t,offset,box)<0)return -1;
        out.width=signed32(static_cast<std::uint32_t>(box.right)-static_cast<std::uint32_t>(box.left)+1u);
        out.height=signed32(static_cast<std::uint32_t>(box.bottom)-static_cast<std::uint32_t>(box.top)+1u);
        out.top=(t.flags&1)?signed32(0u-static_cast<std::uint32_t>(box.bottom)):box.top;
    }
    return 0;
}
}
