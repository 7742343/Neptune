#include "font_tables.hpp"
#include <cstring>
namespace neptune::font {
namespace {
std::uint16_t be16(const Header& h,std::uint32_t offset){const auto* p=h.data+offset;return static_cast<std::uint16_t>((std::uint32_t(p[0])<<8)|p[1]);}
std::uint32_t be32(const Header& h,std::uint32_t offset){const auto* p=h.data+offset;return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|p[3];}
std::int16_t signed16(std::uint16_t v){std::int16_t r;std::memcpy(&r,&v,2);return r;}
}
int cmap_groups(const Header& h,std::uint32_t offset,std::uint16_t ch,std::uint16_t& out,std::uint32_t kind){
    out=0;
    if(offset+16u>h.byte_size)return -1;
    const auto length=be32(h,offset+4u);
    if(length<=15 || length+offset>h.byte_size)return -1;
    const auto count=be32(h,offset+12u);
    for(std::uint32_t i=0;i<count;++i){
        const auto r=offset+i*12u;const auto start=be32(h,r+16u);
        if(start<=ch && ch<=be32(h,r+20u)){
            out=be16(h,offset+(i+2u)*12u+2u);
            if(kind==12)out=static_cast<std::uint16_t>(out-static_cast<std::uint16_t>(start)+ch);
            return 0;
        }
    }
    return 0;
}
int cmap_segments(const Header& h,std::uint32_t offset,std::uint16_t ch,std::uint16_t& out){
    const auto end=offset+8u;if(end>h.byte_size)return -1;
    const auto size=be16(h,offset);if(!size || (size&1))return -1;
    const auto start=offset+10u+size,delta=start+size,range=delta+size;
    if(range+size>h.byte_size)return -1;
    // A788C is lower_bound on [0,n-1], not std::lower_bound with an end sentinel.
    std::uint32_t lo=0,hi=(size>>1)-1u;
    while(lo!=hi){const auto mid=lo+((hi-lo)>>1);if(ch>be16(h,end+mid*2u))lo=mid+1u;else hi=mid;}
    const auto index=lo*2u;const auto first=be16(h,start+index);
    if(first>ch)return 0; // direct helper intentionally preserves old output
    const auto bias=be16(h,delta+index),displacement=be16(h,range+index);
    if(!displacement){out=static_cast<std::uint16_t>(bias+ch);return 0;}
    const auto location=std::uint32_t(displacement)+index+(std::uint32_t(ch)-first)*2u+range;
    if(location+2u>h.byte_size)return -1;
    const auto value=be16(h,location);out=value?static_cast<std::uint16_t>(value+bias):0;return 0;
}
int cmap_trimmed(const Header& h,std::uint32_t offset,std::uint16_t ch,std::uint16_t& out){
    if(offset+4u>h.byte_size)return -1;
    const auto first=be16(h,offset),count=be16(h,offset+2u);
    if(offset+4u+std::uint32_t(count)*2u>h.byte_size || first>ch)return -1;
    const auto index=static_cast<std::uint16_t>(ch-first);if(index>=count)return -1;
    out=be16(h,offset+(std::uint32_t(index)+2u)*2u);return 0;
}
int glyph_index(const Header& h,std::uint16_t ch,std::uint16_t& out){
    out=0;const auto c=h.cmap;
    if(c+4u>h.byte_size)return -2;
    const std::uint32_t count=be16(h,c+2u);
    if(c+4u+count*8u>h.byte_size)return -3;
    for(std::uint32_t i=0;i<count;++i){
        const auto record=c+4u+i*8u;
        const auto encoding=std::uint32_t(be16(h,record))*64u+be16(h,record+2u);
        if(encoding==4 || encoding==0xca){
            const auto sub=c+be32(h,record+4u);
            if(sub+8u>h.byte_size)return -3;
            if(be16(h,sub)!=12)return -4;
            return cmap_groups(h,sub,ch,out,12);
        }
    }
    for(std::uint32_t i=0;i<count;++i){
        const auto record=c+4u+i*8u;
        const auto encoding=std::uint32_t(be16(h,record))*64u+be16(h,record+2u);
        if(encoding==3 || encoding==0xc1){
            const auto sub=c+be32(h,record+4u);
            if(sub+6u>h.byte_size)return -5;
            const auto kind=be16(h,sub);
            if(kind==4)return cmap_segments(h,sub+6u,ch,out);
            if(kind==6)return cmap_trimmed(h,sub+6u,ch,out);
            return -6;
        }
    }
    return -7;
}
int horizontal_metrics(const Header& h,std::uint16_t glyph,std::uint32_t& advance,std::int32_t& bearing){
    std::uint32_t offset=h.hmtx;
    if(glyph<h.horizontal_metrics){
        offset+=std::uint32_t(glyph)*4u;if(offset+4u>h.byte_size)return -1;
        advance=be16(h,offset);bearing=signed16(be16(h,offset+2u));return 0;
    }
    offset+=std::uint32_t(h.horizontal_metrics)*4u;
    if(offset<4 || offset>h.byte_size)return -1;
    advance=be16(h,offset-4u); // preserved even if the later bearing read fails
    offset+=(std::uint32_t(glyph)-h.horizontal_metrics)*2u;
    if(offset+2u>h.byte_size)return -1;
    bearing=signed16(be16(h,offset));return 0;
}
int glyph_offset(const Header& h,std::uint16_t glyph,std::uint32_t& out){
    std::uint32_t a,b;
    if(h.loca_format==0){
        const auto offset=h.loca+std::uint32_t(glyph)*2u;if(offset+4u>h.byte_size)return -1;
        a=std::uint32_t(be16(h,offset))*2u;b=std::uint32_t(be16(h,offset+2u))*2u;
    }else{
        const auto offset=h.loca+std::uint32_t(glyph)*4u;if(offset+8u>h.byte_size)return -1;
        a=be32(h,offset);b=be32(h,offset+4u);
    }
    out=a==b?0:a+h.glyf;return 0;
}
int vertical_metrics(const Transform& t,VerticalMetrics& out){
    out={0,0,0};const auto& h=*t.font;const double scale=t.height/static_cast<double>(h.units_per_em);
    out.ascender=static_cast<float>(static_cast<double>(signed16(be16(h,h.hhea+4u)))*scale);
    out.descender=static_cast<float>(static_cast<double>(signed16(be16(h,h.hhea+6u)))*scale);
    out.line_gap=static_cast<float>(static_cast<double>(signed16(be16(h,h.hhea+8u)))*scale);
    return 0;
}
}
