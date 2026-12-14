#include "trajectory_draw.hpp"
#include "actor_projection.hpp"
#include "../graphics_math/trig.hpp"
#include <algorithm>
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle::trajectory {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::int32_t i){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),i));}
bool before(float a,float b){return _mm_comilt_ss(_mm_set_ss(a),_mm_set_ss(b));}
bool at_least(float a,float b){return _mm_comige_ss(_mm_set_ss(a),_mm_set_ss(b));}
bool after(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b));}
}
void draw_hits(const Vector* points,const Vector* first,const Vector* second,
               std::int32_t count,const float* times,float start,float end,
               std::uint32_t color,float thickness,float radius,std::uint8_t latest_only,
               draw::Writer& writer,const AimProjectionContext& context){
    if(count<=0)return;
    const auto eligible=[&](std::int32_t i){
        if(!times)return true;
        if(!before(start,0.f)&&at_least(start,times[i]))return false;
        return !after(times[i],end);
    };
    std::int32_t begin=0;
    if(latest_only){begin=-1;for(std::int32_t i=0;i<count;++i)if(eligible(i))begin=i;if(begin<0)return;count=begin+1;}
    constexpr auto tau=std::bit_cast<float>(0x40c90fdbu);
    for(auto i=begin;i<count;++i){
        if(!eligible(i))continue;
        const auto& p=points[i];const auto& a=first[i];const auto& b=second[i];
        if(a[0]==0.f&&a[1]==0.f&&a[2]==0.f)continue;
        const auto screen=div(mul(point_screen_size(p.data(),radius,context.camera,context.projection),tau),6.f);
        const auto segments=std::clamp(_mm_cvttss_si32(_mm_round_ps(_mm_set_ss(screen),0xa)),8,64);
        const auto step=div(tau,integer(segments));draw::Point previous{};bool previous_valid=false;
        for(std::int32_t j=0;j<=segments;++j){
            const auto angle=mul(integer(j),step),cosine=graphics_math::cosine(angle),sine=graphics_math::sine(angle);
            Vector ring;for(unsigned k=0;k<3;++k)ring[k]=add(mul(add(mul(sine,b[k]),mul(cosine,a[k])),radius),p[k]);
            draw::Point current;const auto valid=project_in_viewport(ring.data(),current,context);
            if(valid&&previous_valid)draw::op02(writer,previous,current,color,thickness);
            previous=current;previous_valid=valid;
        }
        draw::Point center;if(!project_in_viewport(p.data(),center,context))continue;
        const auto raw=point_screen_size(p.data(),5.f,context.camera,context.projection);
        const auto size=_mm_cvtss_f32(_mm_min_ss(_mm_set_ss(8.f),_mm_max_ss(_mm_set_ss(2.f),_mm_set_ss(raw))));
        const auto half=mul(thickness,.5f);
        draw::op02(writer,{sub(center.x,size),center.y},{add(size,center.x),center.y},color,half);
        draw::op02(writer,{center.x,sub(center.y,size)},{center.x,add(size,center.y)},color,half);
    }
}
}
