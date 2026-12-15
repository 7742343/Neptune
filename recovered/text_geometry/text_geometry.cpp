#include "text_geometry.hpp"
#include "arc_tables.hpp"
#include <cmath>
#include <cstring>
#include <immintrin.h>

namespace neptune::geometry {
namespace {
float minimum(float x,float y){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(x),_mm_set_ss(y)));}
float maximum(float x,float y){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(x),_mm_set_ss(y)));}
float nearest(float x){return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(x),8));}
float ceiling(float x){return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(x),10));}
float floor_value(float x){return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(x),9));}
float inverse_sqrt(float x){return _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x)));}
std::int32_t to_i32(float x){return _mm_cvttss_si32(_mm_set_ss(x));}
std::int64_t to_i64(float x){return _mm_cvttss_si64(_mm_set_ss(x));}
template<class T>std::uintptr_t address(T* p){return reinterpret_cast<std::uintptr_t>(p);}
std::int64_t difference(const void* a,const void* b){return static_cast<std::int64_t>(address(a)-address(b));}
float clamp01(float x){return 0.0f>x?0.0f:minimum(1.0f,x);}
}
float arc_acos(float value){
    // Original SSE polynomial and sign-mask selection; do not replace with libm.
    const auto input=_mm_set_ss(value);
    const auto abs_mask=_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff));
    const auto sign=_mm_andnot_ps(abs_mask,input),magnitude=_mm_and_ps(abs_mask,input);
    const auto small=_mm_cmple_ps(magnitude,_mm_set1_ps(0.5f));
    const auto negative=_mm_cmplt_ps(input,_mm_setzero_ps());
    const auto root=_mm_sqrt_ps(_mm_mul_ps(_mm_set1_ps(0.5f),_mm_sub_ps(_mm_set1_ps(1.0f),magnitude)));
    const auto y=_mm_or_ps(_mm_and_ps(magnitude,small),_mm_andnot_ps(small,root));
    const auto y2=_mm_mul_ps(y,y),y4=_mm_mul_ps(y2,y2);
    auto p=_mm_add_ps(_mm_mul_ps(_mm_set1_ps(0.023994015529751778f),y4),_mm_set1_ps(0.07494696974754333f));
    auto q=_mm_add_ps(_mm_mul_ps(_mm_set1_ps(0.04241734370589256f),y4),_mm_set1_ps(0.045520633459091187f));
    p=_mm_add_ps(_mm_mul_ps(p,y4),_mm_set1_ps(1.0f));
    q=_mm_add_ps(_mm_mul_ps(y4,q),_mm_set1_ps(0.16666781902313232f));
    const auto polynomial=_mm_mul_ps(_mm_add_ps(p,_mm_mul_ps(y2,q)),y);
    const auto twice_signed=_mm_or_ps(_mm_add_ps(polynomial,polynomial),sign);
    const auto outer=_mm_add_ps(_mm_and_ps(negative,_mm_set1_ps(3.1415927410125732f)),twice_signed);
    const auto inner=_mm_sub_ps(_mm_set1_ps(1.5707963705062866f),_mm_or_ps(polynomial,sign));
    return _mm_cvtss_f32(_mm_or_ps(_mm_and_ps(inner,small),_mm_andnot_ps(small,outer)));
}
void reserve(Buffers& b,const font::RasterMemory& m,std::uint32_t ni,std::uint32_t nv,Vertex** outv,std::uint32_t** outi){
    // A frame reset moves the cursors back to the base without releasing storage.
    const auto needv=address(b.vertex_cursor)+std::uint64_t(nv)*20;
    if(needv>address(b.vertex_end)){
        auto* old=b.vertex_base;
        const auto bytes=(static_cast<std::int64_t>(needv-address(old))/800000+1)*800000;
        b.vertex_base=static_cast<Vertex*>(m.allocate(m.user,static_cast<std::size_t>(bytes)));
        b.vertex_end=reinterpret_cast<std::uint8_t*>(address(b.vertex_base)+bytes);
        const auto used=difference(b.vertex_cursor,old)/20;
        if(used)std::memcpy(b.vertex_base,old,static_cast<std::size_t>(used*20));
        if(old)m.release(m.user,old);
        b.vertex_cursor=reinterpret_cast<Vertex*>(address(b.vertex_base)+used*20);
        if(outv)*outv=b.vertex_cursor;
    }
    const auto needi=address(b.index_cursor)+std::uint64_t(ni)*4;
    if(needi>address(b.index_end)){
        auto* old=b.index_base;
        const auto bytes=((static_cast<std::int64_t>(needi-address(old))>>2)/100000+1)*400000;
        b.index_base=static_cast<std::uint32_t*>(m.allocate(m.user,static_cast<std::size_t>(bytes)));
        b.index_end=reinterpret_cast<std::uint8_t*>(address(b.index_base)+bytes);
        const auto used=difference(b.index_cursor,old)>>2;
        if(used)std::memcpy(b.index_base,old,static_cast<std::size_t>(used*4));
        if(old)m.release(m.user,old);
        b.index_cursor=reinterpret_cast<std::uint32_t*>(address(b.index_base)+used*4);
        if(outi)*outi=b.index_cursor;
    }
}
void quad(Buffers& b,const font::RasterMemory& m,const Point& lo,const Point& hi,const Point& uvlo,const Point& uvhi,std::uint32_t c0,std::uint32_t c1,std::uint32_t c2,std::uint32_t c3){
    const auto start=static_cast<std::uint32_t>(difference(b.vertex_cursor,b.vertex_base)/20);
    auto* v=b.vertex_cursor;auto* i=b.index_cursor;reserve(b,m,6,4,&v,&i);
    i[0]=start;i[1]=start+1;i[2]=start+2;i[3]=start;i[4]=start+2;i[5]=start+3;
    v[0]={lo,uvlo,c0};v[1]={{hi.x,lo.y},{uvhi.x,uvlo.y},c1};
    v[2]={hi,uvhi,c2};v[3]={{lo.x,hi.y},{uvlo.x,uvhi.y},c3};
    b.vertex_cursor=v+4;b.index_cursor=i+6;
}
void solid_quad(Buffers& b,const font::RasterMemory& m,const Point& lo,const Point& hi,std::uint32_t color){
    const Point uv=b.white_uv;quad(b,m,lo,hi,uv,uv,color,color,color,color);
}
void convex_fill(Buffers& b,const font::RasterMemory& m,const Point* points,std::uint32_t count,std::uint32_t color){
    if(static_cast<std::int32_t>(count)<3)return;
    auto* v=b.vertex_cursor;auto* i=b.index_cursor;
    const auto first=static_cast<std::uint32_t>(difference(v,b.vertex_base)/20);
    const auto uv=b.white_uv;reserve(b,m,count*9-6,count*2,&v,&i);
    for(std::uint32_t n=2;n<count;++n){*i++=first;*i++=first+n*2-2;*i++=first+n*2;}
    if(b.normal_capacity<static_cast<std::int32_t>(count)){
        if(b.normals)m.release(m.user,b.normals);
        b.normal_capacity=static_cast<std::int32_t>((count/600+1)*600);
        b.normals=static_cast<Point*>(m.allocate(m.user,static_cast<std::size_t>(b.normal_capacity)*8));
    }
    for(std::uint32_t n=0,previous=count-1;n<count;previous=n++){
        float dx=points[n].x-points[previous].x,dy=points[n].y-points[previous].y;
        const float length2=dy*dy+dx*dx;
        if(length2>0.0f){const float inv=inverse_sqrt(length2);dx*=inv;dy*=inv;}
        b.normals[previous]={dy,-dx};
    }
    for(std::uint32_t n=0,previous=count-1;n<count;previous=n++){
        float nx=(b.normals[n].x+b.normals[previous].x)*0.5f;
        float ny=(b.normals[previous].y+b.normals[n].y)*0.5f;
        const float length2=ny*ny+nx*nx;
        if(length2>1.0e-6f){const float scale=minimum(100.0f,1.0f/length2);nx*=scale;ny*=scale;}
        nx*=0.5f;ny*=0.5f;
        v[0]={{points[n].x-nx,points[n].y-ny},uv,color};
        v[1]={{nx+points[n].x,ny+points[n].y},uv,color&0x00ffffff};v+=2;
        const auto current=first+n*2,prior=first+previous*2;
        i[0]=current;i[1]=prior;i[2]=prior+1;i[3]=prior+1;i[4]=current+1;i[5]=current;i+=6;
    }
    b.vertex_cursor=v;b.index_cursor=i;
}
void path_append(Buffers& b,const Point& p){const auto next=b.path_count+1;if(next<=1440){b.path[b.path_count]=p;b.path_count=next;}}
void path_arc(Buffers& b,const Point& center,float radius,std::int32_t start,std::int32_t end,std::int32_t step){
    if(0.5f>radius){path_append(b,center);return;}
    if(step<1){
        const auto r=to_i32(ceiling(radius));std::int32_t segments;
        if(r<1440)segments=detail::arc_segments[r];
        else{
            const float angle=arc_acos(1.0f-minimum(0.12f,radius)/radius);
            const auto requested=((to_i32(ceiling(3.1415927410125732f/angle))+1)/2)*2;
            segments=requested>512?512:requested;if(requested<4)segments=4;
        }
        step=1440/segments;
    }
    if(step>360)step=360;else if(step<1)step=1;
    const auto span=end>=start?end-start:start-end;
    auto count=span+1,first_step=step;bool extra=false;
    if(step>1){count=span/step+1;if(span%step>0){++count;extra=true;if(span>0)first_step=step-(step-span%step)/2;}}
    const auto new_count=b.path_count+static_cast<std::uint32_t>(count);if(new_count>1440)return;
    auto* out=b.path+b.path_count;b.path_count=new_count;
    auto index=start;if(static_cast<std::uint32_t>(index)>1439){index%=1440;if(index<0)index+=1440;}
    auto append=[&](std::int32_t n){const auto p=detail::arc_points[n];*out++={radius*p.x+center.x,radius*p.y+center.y};};
    if(end<start){do{if(index<0)index+=1440;append(index);start-=first_step;index-=first_step;first_step=step;}while(start>=end);}
    else{do{if(index>=1440)index-=1440;append(index);start+=first_step;index+=first_step;first_step=step;}while(start<=end);}
    if(extra){auto n=end%1440;if(n<0)n+=1440;append(n);}
}
void path_arc12(Buffers& b,const Point& c,float r,std::int32_t start,std::int32_t end){
    if(0.5f>r)path_append(b,c);else path_arc(b,c,r,start*120,end*120,0);
}
void path_rectangle(Buffers& b,const Point& lo,const Point& hi,float radius,std::uint16_t flags){
    const float factor=(flags&0xf0)?0.5f:1.0f;
    radius=minimum(radius,std::fabs(hi.x-lo.x)*factor-1.0f);
    radius=minimum(radius,std::fabs(hi.y-lo.y)*factor-1.0f);
    if(0.5f>radius||(flags&0x1f0)==0x100){path_append(b,lo);path_append(b,{hi.x,lo.y});path_append(b,hi);path_append(b,{lo.x,hi.y});return;}
    const float tl=(flags&0x10)?radius:0.0f,tr=(flags&0x20)?radius:0.0f,br=(flags&0x80)?radius:0.0f,bl=(flags&0x40)?radius:0.0f;
    path_arc12(b,{lo.x+tl,lo.y+tl},tl,6,9);path_arc12(b,{hi.x-tr,tr+lo.y},tr,9,12);
    path_arc12(b,{hi.x-br,hi.y-br},br,0,3);path_arc12(b,{bl+lo.x,hi.y-bl},bl,3,6);
}
void path_fill(Buffers& b,const font::RasterMemory& m,std::uint32_t color){convex_fill(b,m,b.path,b.path_count,color);b.path_count=0;}
void rectangle(Buffers& b,const font::RasterMemory& m,const Point& lo,const Point& hi,std::uint32_t color,float radius,std::uint16_t flags){
    if(0.5f>radius||(flags&0x1f0)==0x100)solid_quad(b,m,lo,hi,color);
    else{path_rectangle(b,lo,hi,radius,flags);path_fill(b,m,color);}
}
std::uint32_t hsv(float hue,float saturation,float value,std::uint8_t alpha){
    const float wrapped=hue-floor_value(hue*0.0027777778450399637f)*360.0f;
    const float s=clamp01(saturation),v=clamp01(value),h=wrapped*0.01666666753590107f;
    const auto sector=to_i32(h);const float f=h-static_cast<float>(sector);
    const float p=(1.0f-s)*v,q=(1.0f-f*s)*v,t=(1.0f-(1.0f-f)*s)*v;
    float r,g,blue;
    switch(sector){case 0:r=v;g=t;blue=p;break;case 1:r=q;g=v;blue=p;break;case 2:r=p;g=v;blue=t;break;case 3:r=p;g=q;blue=v;break;case 4:r=t;g=p;blue=v;break;default:r=v;g=p;blue=q;break;}
    auto result=(static_cast<std::uint32_t>(alpha)<<8)|static_cast<std::uint32_t>(to_i64(blue*255.0f+0.5f));
    result=(result<<8)|static_cast<std::uint32_t>(to_i64(g*255.0f+0.5f));
    return (result<<8)|static_cast<std::uint32_t>(to_i64(r*255.0f+0.5f));
}
std::uint32_t color_lerp(std::uint32_t a,std::uint32_t b,float amount){
    const float t=clamp01(amount);
    auto channel=[&](unsigned shift){const auto x=static_cast<std::int32_t>((a>>shift)&255),y=static_cast<std::int32_t>((b>>shift)&255);return static_cast<std::uint32_t>(to_i32(static_cast<float>(y-x)*t+static_cast<float>(x)));};
    return (((channel(24)<<8)|channel(16))<<16)|(channel(8)<<8)|channel(0);
}
void text(Buffers& b,font::FontCache& cache,TextScratch& scratch,const Point& position,std::uint32_t foreground,std::uint32_t outline,std::uint32_t background,float size,const char16_t* string,std::int32_t bytes,std::uint16_t flags){
    auto* group=font::find_group(cache,size,false);
    std::uint64_t count;
    if(bytes)count=(static_cast<std::uint64_t>(static_cast<std::int64_t>(bytes))>>1)-1;
    else{count=0;while(string[count])++count;}
    const auto signed_count=static_cast<std::int32_t>(count);
    if(signed_count>scratch.capacity){
        if(scratch.glyphs)cache.memory.release(cache.memory.user,scratch.glyphs);
        scratch.capacity=(signed_count/100+1)*100;
        scratch.glyphs=static_cast<font::GlyphSlot**>(cache.memory.allocate(cache.memory.user,static_cast<std::size_t>(scratch.capacity)*8));
    }
    count=static_cast<std::uint64_t>(static_cast<std::int64_t>(signed_count));float width=0.0f;
    for(std::uint64_t n=0;n<count;++n){auto* g=font::find_glyph(cache,*group,string[n],(flags&0x200)!=0,false);if(g->ready){scratch.glyphs[n]=g;width+=g->metrics.advance;}}
    width+=scratch.glyphs[0]->metrics.bearing;
    float x=nearest(position.x);if(flags&0x1000)x-=nearest(width*0.5f);
    const float y=size/10.0f+nearest(position.y);
    if(flags&0x400){const float h=ceiling(group->vertical.ascender);rectangle(b,cache.memory,{x-1.0f,y-1.0f},{x+width+1.0f,y+h+1.0f},background,ceiling(minimum(width,h)*0.25f),flags&0x1f0);}
    const float baseline=ceiling((y+group->vertical.ascender)+group->vertical.descender);
    auto emit=[&](const font::GlyphSlot& g,float at,bool border,std::uint32_t left,std::uint32_t right){
        const float gx=at+g.metrics.bearing,gy=static_cast<float>(g.metrics.top)+baseline;
        const float pad=border?1.0f:0.0f;
        const auto& uv=border?g.outline_uv:g.normal_uv;
        // Avoid subtracting/adding zero in the normal path: signed zero is observable.
        const Point lo=border?Point{gx-pad,gy-pad}:Point{gx,gy};
        const Point hi=border?Point{static_cast<float>(g.metrics.width)+gx+pad,static_cast<float>(g.metrics.height)+gy+pad}:Point{static_cast<float>(g.metrics.width)+gx,static_cast<float>(g.metrics.height)+gy};
        quad(b,cache.memory,lo,hi,{uv[0],uv[1]},{uv[2],uv[3]},left,right,right,left);
    };
    if(flags&0x200){float at=x;for(std::uint64_t n=0;n<count;++n){const auto& g=*scratch.glyphs[n];if(!g.empty)emit(g,at,true,outline,outline);at+=g.metrics.advance;}}
    const auto mode=flags&0x2800;
    if(!mode&&foreground){for(std::uint64_t n=0;n<count;++n){const auto& g=*scratch.glyphs[n];if(!g.empty)emit(g,x,false,foreground,foreground);x+=g.metrics.advance;}return;}
    const float scale=1.0f/maximum(width,1.0f);
    const float time=static_cast<float>(scratch.now/scratch.clock_divisor);
    const float phase=time*0.0005000000237487257f,negative_phase=(-time)*0.11999999731779099f;
    float at=x;
    for(std::uint64_t n=0;n<count;++n){const auto& g=*scratch.glyphs[n];if(!g.empty){
        const float left=at+g.metrics.bearing,right=static_cast<float>(g.metrics.width)+left;
        std::uint32_t lc,rc;
        if(mode&0x2000){auto mix=[&](float p){const float v=(p-x)*scale-phase;const float f=v-floor_value(v);const float twice=f+f;return color_lerp(0xffffcc33,0xffff33cc,0.5f>f?twice:2.0f-twice);};lc=mix(left);rc=mix(right);}
        else{lc=hsv(((left-x)*scale)*300.0f+negative_phase,1.0f,1.0f,255);rc=hsv(((right-x)*scale)*300.0f+negative_phase,1.0f,1.0f,255);}
        emit(g,at,false,lc,rc);
    }at+=g.metrics.advance;}
}
}
