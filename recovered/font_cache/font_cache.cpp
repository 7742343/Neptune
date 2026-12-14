#include "font_cache.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <smmintrin.h>
namespace neptune::font {
namespace {
[[noreturn]] void fail(FontCache& c,const char* reason){c.memory.fail_fast(c.memory.user,reason);std::abort();}
float nearest(float v){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(v),8));}
float up(float v){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(v),10));}
float min32(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float max32(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
void uv(std::array<float,4>& out,resource_core::AtlasPosition p,std::uint16_t w,std::uint16_t h){
    constexpr float scale=1.0f/2048.0f;
    out={float(p.x)*scale,float(p.y)*scale,float(std::uint32_t(p.x)+w)*scale,float(std::uint32_t(p.y)+h)*scale};
}
}
void initialize_group(FontCache& c,FontGroup& g){
    g.glyphs=static_cast<GlyphSlot*>(c.memory.allocate(c.memory.user,0x40000));
    std::memset(g.glyphs,0,0x40000);
    const float height=g.size*1.1f;
    g.bitmap=nullptr;g.bitmap_capacity=0;
    g.transform.font=&c.font->header;g.transform.width=double(height);g.transform.height=double(height);
    g.transform.translate_x=0.0;g.transform.translate_y=0.0;g.transform.flags=1;
    vertical_metrics(g.transform,g.vertical);
}
FontGroup* find_group(FontCache& c,float size,bool lookup_only){
    std::uint32_t u;std::memcpy(&u,&size,4);u^=u>>16;
    for(unsigned i=0;i<512;++i,++u){auto& g=c.groups[u&511];
        if(!g.occupied){if(lookup_only)return nullptr;g.size=size;initialize_group(c,g);_mm_sfence();g.occupied=1;return &g;}
        if(g.size==size)return &g;
    }
    fail(c,"Fatal Error : Graph group hashmap is full!");
}
void build_glyph(FontCache& c,FontGroup& g,GlyphSlot& slot,std::uint16_t codepoint,bool outline){
    slot.occupied=1;slot.codepoint=codepoint;bool ready=false;
    if(glyph_index(*g.transform.font,codepoint,slot.glyph)>=0 && glyph_metrics(g.transform,slot.glyph,slot.metrics)>=0){
        auto& m=slot.metrics;m.advance=nearest(m.advance);m.bearing=up(m.bearing);
        if(!m.width || !m.height){slot.empty=1;slot.ready=1;return;}
        slot.empty=0;const auto needed=(std::uint32_t(m.width)+2u)*(std::uint32_t(m.height)+2u);
        if(g.bitmap_capacity<needed){if(g.bitmap)c.memory.release(c.memory.user,g.bitmap);g.bitmap_capacity=needed;g.bitmap=static_cast<std::uint8_t*>(c.memory.allocate(c.memory.user,needed));}
        ready=glyph_bitmap(*c.font,g.transform,slot.glyph,{g.bitmap,m.width,m.height},c.memory)>=0;
    }
    slot.ready=ready?1:0;if(!ready)return;
    const auto width=static_cast<std::uint16_t>(slot.metrics.width),height=static_cast<std::uint16_t>(slot.metrics.height);
    if(!slot.normal_uploaded){
        const auto p=c.atlas->reserve(static_cast<std::uint16_t>(width+1u),static_cast<std::uint16_t>(height+1u));
        const auto batch=static_cast<std::uint16_t>(1024u/width);std::uint16_t row=0;
        while(row<height){const auto rows=std::min<std::uint16_t>(static_cast<std::uint16_t>(height-row),batch);
            for(std::uint32_t y=0;y<rows;++y)for(std::uint32_t x=0;x<width;++x){
                const auto alpha=g.bitmap[(std::uint32_t(row)+y)*width+x];
                c.staging_rgba[y*width+x]=alpha?(std::min<std::uint32_t>(std::uint32_t(alpha)+40u,255u)<<24)|0x00ffffffu:0;
            }
            c.atlas->upload({{p.x,static_cast<std::uint16_t>(p.y+row)},width,rows,reinterpret_cast<const std::uint8_t*>(c.staging_rgba),std::uint32_t(width)*4u});row=static_cast<std::uint16_t>(row+rows);
        }
        uv(slot.normal_uv,p,width,height);slot.normal_uploaded=1;
    }
    if(outline && !slot.outline_uploaded){
        const auto w=static_cast<std::uint16_t>(width+2u),h=static_cast<std::uint16_t>(height+2u);
        const auto p=c.atlas->reserve(static_cast<std::uint16_t>(w+1u),static_cast<std::uint16_t>(height+3u));
        const auto batch=static_cast<std::uint16_t>(1024u/w);std::uint16_t row=0;
        auto pixel=[&](int x,int y)->unsigned {return x<0 || y<0 || x>=width || y>=height?0u:g.bitmap[std::uint32_t(y)*width+std::uint32_t(x)];};
        while(row<h){const auto rows=std::min<std::uint16_t>(static_cast<std::uint16_t>(h-row),batch);
            for(std::uint32_t y=0;y<rows;++y)for(std::uint32_t x=0;x<w;++x){
                const int sx=int(x)-1,sy=int(row+y)-1;
                const auto corners=pixel(sx+1,sy+1)+pixel(sx-1,sy+1)+pixel(sx+1,sy-1)+pixel(sx-1,sy-1);
                const auto sides=pixel(sx,sy+1)+pixel(sx+1,sy)+pixel(sx-1,sy)+pixel(sx,sy-1);
                const float weight=(float(corners)*0.5f+float(sides))+float(pixel(sx,sy))*1.5f;
                const auto alpha=static_cast<std::uint8_t>(_mm_cvttss_si32(_mm_set_ss(min32(nearest(weight),255.0f))));
                c.staging_rgba[y*w+x]=alpha?0xffffffffu:0;
            }
            c.atlas->upload({{p.x,static_cast<std::uint16_t>(p.y+row)},w,rows,reinterpret_cast<const std::uint8_t*>(c.staging_rgba),std::uint32_t(w)*4u});row=static_cast<std::uint16_t>(row+rows);
        }
        uv(slot.outline_uv,p,w,h);slot.outline_uploaded=1;
    }
}
GlyphSlot* find_glyph(FontCache& c,FontGroup& g,std::uint32_t codepoint,bool outline,bool lookup_only){
    auto index=codepoint&65535u;
    for(unsigned i=0;i<4096;++i,++index){auto& slot=g.glyphs[index&4095u];
        if(!slot.occupied){if(lookup_only)return nullptr;build_glyph(c,g,slot,static_cast<std::uint16_t>(codepoint),outline);return &slot;}
        if(slot.codepoint==static_cast<std::uint16_t>(codepoint)){
            if(!outline || slot.outline_uploaded || slot.empty)return &slot;
            if(lookup_only)return nullptr;
            build_glyph(c,g,slot,static_cast<std::uint16_t>(codepoint),true);return &slot;
        }
    }
    fail(c,"Fatal Error : Codepoint hashmap is full!");
}
float measure_text(FontCache& c,float size,const char16_t* text,std::uint64_t count,float* height,bool lookup_only){
    if(!count)while(text[count])++count;
    auto* g=find_group(c,size,lookup_only);
    if(!g){if(height)*height=up(size);return static_cast<float>(count)*size;}
    float width=0.0f;
    for(std::uint64_t i=0;i<count;++i){auto* slot=find_glyph(c,*g,text[i],false,lookup_only);
        if(!slot)width=width+g->vertical.ascender;
        else if(slot->ready){if(!i)width=width+slot->metrics.bearing;width=width+slot->metrics.advance;}
    }
    if(height)*height=up(g->vertical.ascender);
    return width;
}
std::uint64_t measure_multiline(FontCache& c,const char16_t* text,float size,float& width){
    std::uint64_t lines=0;float maximum=0.0f;const char16_t* begin=text;
    for(;*text;++text){if(*text==u'\n'){maximum=max32(measure_text(c,size,begin,static_cast<std::uint64_t>(text-begin),nullptr,false),maximum);begin=text;++lines;}}
    width=max32(measure_text(c,size,begin,static_cast<std::uint64_t>(text-begin),nullptr,false),maximum);return lines;
}
}
