#include "badges.hpp"
#include "badge_tables.hpp"
#include <smmintrin.h>
#include <exception>
namespace neptune::geometry {
namespace {
std::int32_t size_index(float size,bool doubled) {
    const float base=static_cast<float>(doubled?8:4),step=static_cast<float>(doubled?2:1);
    const auto index=_mm_cvttss_si32(_mm_set_ss((size-base)/step+0.5f));
    return index<0?0:index>21?21:index;
}
std::uint32_t image_name_hash(char kind,std::int32_t size,bool doubled) {
    // Partial evaluation of the original "tb_%c%d%s.png" names. The caller's
    // clamped size is 4..50, so this emits exactly the original formatter bytes.
    char name[24]={'t','b','_',kind};unsigned n=4;
    if(size>=10)name[n++]=static_cast<char>('0'+size/10);
    name[n++]=static_cast<char>('0'+size%10);
    if(doubled){name[n++]='_';name[n++]='2';name[n++]='x';}
    name[n++]='.';name[n++]='p';name[n++]='n';name[n++]='g';
    std::uint32_t hash=0;
    for(unsigned i=0;i<n;++i)hash=hash*131u+static_cast<std::int8_t>(name[i]);
    return hash;
}
}
[[noreturn]] void drawing_failure(const DrawFailures& errors,DrawFailureKind kind,std::uint32_t value) {
    errors.fail(errors.user,kind,value);std::terminate();
}
const resource_core::TextureSlot& require_texture(const resource_core::TextureIndex& textures,const DrawFailures& errors,std::uint32_t hash) {
    const auto* slot=textures.lookup(hash);
    if(!slot)drawing_failure(errors,DrawFailureKind::missing_texture,hash);
    return *slot;
}
float pixel_floor(float x) {return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(x),9));}
void numeric_badge(Buffers& b,const font::RasterMemory& memory,const resource_core::TextureIndex& textures,const DrawFailures& errors,float display_scale,
                   const Point& center,float circle_size,std::uint32_t color,std::uint32_t number,float digit_size) {
    const bool doubled=display_scale>1.0f;const std::int32_t step=doubled?2:1,base=doubled?8:4;
    const std::int32_t circle_pixels=size_index(circle_size,doubled)*step+base;
    const auto& circle=require_texture(textures,errors,image_name_hash('c',circle_pixels,doubled));
    circle_fill(b,memory,center,static_cast<float>(circle_pixels)+1.100000023841858f,0xff222222u,0);
    const float hx=static_cast<float>(circle.width)*0.5f,hy=static_cast<float>(circle.height)*0.5f;
    quad(b,memory,{center.x-hx,center.y-hy},{hx+center.x,center.y+hy},{circle.u0,circle.v0},{circle.u1,circle.v1},color,color,color,color);
    auto index=size_index(digit_size,doubled);std::int32_t digits[3];unsigned count=0;
    const auto signed_number=static_cast<std::int32_t>(number);
    if(signed_number>=100)digits[count++]=static_cast<std::int32_t>((number/100u)%10u);
    if(signed_number>9)digits[count++]=(signed_number/10)%10;
    digits[count++]=signed_number%10;
    // Preserve signed/unsigned mixed arithmetic, including the negative
    // remainder's reads preceding row zero; no invented number clamp.
    const auto* widths=doubled?badge_tables::width2x:badge_tables::width;
    const auto* offsets=doubled?badge_tables::offset2x:badge_tables::offset;
    const bool small=10.0f>=digit_size;
    const float circle_float=static_cast<float>(circle_pixels);
    const float max_width=(circle_float+circle_float)*(small?1.0f:0.7799999713897705f);
    auto measure=[&](float spacing) {
        float total=static_cast<float>(count-1)*spacing;
        for(unsigned i=0;i<count;++i)total+=static_cast<float>(widths[index*10+digits[i]]);
        return total;
    };
    while(index>0){if(max_width>=measure(small?0.0f:1.0f))break;--index;}
    float spacing=1.0f;
    if(small){spacing=0.0f;if(count>1 && !(max_width<measure(1.0f)))spacing=1.0f;}
    const float total=measure(spacing);
    const auto& image=require_texture(textures,errors,image_name_hash('d',index*step+base,doubled));
    float x=pixel_floor((center.x-total*0.5f)+0.5f);
    const float y=pixel_floor((center.y-static_cast<float>(image.height)*0.5f)+0.5f);
    for(unsigned i=0;i<count;++i){
        const auto width=widths[index*10+digits[i]],offset=offsets[index*10+digits[i]];
        constexpr float uv_scale=1.0f/2048.0f;
        quad(b,memory,{x,y},{static_cast<float>(width)+x,static_cast<float>(image.height)+y},
             {static_cast<float>(offset)*uv_scale+image.u0,image.v0},
             {static_cast<float>(static_cast<std::uint32_t>(offset)+width)*uv_scale+image.u0,image.v1},
             0xffe5f2f1u,0xffe5f2f1u,0xffe5f2f1u,0xffe5f2f1u);
        x+=static_cast<float>(width)+spacing;
    }
}
}
