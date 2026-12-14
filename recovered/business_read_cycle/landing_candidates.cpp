#include "landing_candidates.hpp"
#include "../graphics_math/trig.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
bool gt(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b));}
float literal(std::uint32_t bits){return std::bit_cast<float>(bits);}
float density_weight(const LandingPoint& a,const LandingPoint& b,const LandingRankParameters& p){
    const auto x=sub(a[0],b[0]),y=sub(a[1],b[1]);const auto squared=add(mul(x,x),mul(y,y));
    if(gt(2500.f,squared))return p.one;
    if(gt(22500.f,squared))return literal(0x3f733333);
    if(gt(62500.f,squared))return p.medium;
    if(gt(122500.f,squared))return literal(0x3f1c28f6);
    if(gt(202500.f,squared))return literal(0x3ed1eb85);
    if(gt(302500.f,squared))return p.quarter;
    if(gt(422500.f,squared))return literal(0x3e0f5c29);
    return 0.f;
}
}
void keep_landing_solution(LandingSolution& s,float pitch,float time){
    if(!_mm_comige_ss(_mm_set_ss(pitch),_mm_set_ss(45.f)))return;
    if(!_mm_comige_ss(_mm_set_ss(85.f),_mm_set_ss(pitch)))return;
    s.pitch=pitch;s.time=time;
}
void seed_landing_candidates(LandingCandidates& s,const LandingPoint& point,float radius){
    const auto turn=literal(0x40c90fdb); //57009/57011 ->177A88 ->rbp+A0
    static constexpr std::array<int,6> counts{8,14,16,20,20,22};
    static constexpr std::array<std::uint32_t,6> radii{0x3e4ccccd,0x3ecccccd,0x3f19999a,0x3f59999a,0x3f933333,0x3fc00000};
    static constexpr std::array<std::uint32_t,6> weights{0x3f733333,0x3f4ccccd,0x3f1c28f6,0x3ed1eb85,0x3e800000,0x3e0f5c29};
    s.points[0]=point;s.weight[0]=1.f;unsigned next=1;
    for(unsigned ring=0;ring<counts.size();++ring){
        const auto scale=mul(literal(radii[ring]),radius),step=div(turn,integer(counts[ring]));
        for(int i=0;i<counts[ring];++i){
            const auto angle=mul(integer(i),step);
            const auto y=add(mul(graphics_math::sine(angle),scale),point[1]);
            const auto z=add(point[2],0.f);
            const auto x=add(mul(graphics_math::cosine(angle),scale),point[0]);
            s.points[next]={x,y,z};s.weight[next]=literal(weights[ring]);++next;
        }
    }
}
void rank_landing_candidates(LandingCandidates& s,float& best_score,const LandingRankParameters& p){
    s.viable_count=0;for(const auto v:s.viable)if(v)++s.viable_count;
    s.selected=-1;
    for(unsigned i=0;i<s.points.size();++i){
        if(!s.valid[i]||!s.viable[i])continue;
        float score=0.f;
        for(unsigned j=0;j<s.points.size();++j)if(s.viable[j])score=add(score,density_weight(s.landing[i],s.points[j],p));
        score=sub(score,mul(s.distance[i],literal(0x3727c5ac)));
        score=add(score,mul(s.weight[i],literal(0x3c23d70a)));
        if(gt(score,best_score)){best_score=score;s.selected=static_cast<std::int32_t>(i);}
    }
    if(s.selected<0){auto distance=p.limit;
        for(unsigned i=0;i<s.points.size();++i)if(s.valid[i]&&!s.collided[i]&&gt(distance,s.distance[i])){
            distance=s.distance[i];s.selected=static_cast<std::int32_t>(i);
        }
    }
    s.coverage=0.f;
    if(s.selected<0||!s.viable[static_cast<unsigned>(s.selected)])return;
    float all=0.f,viable=0.f;
    for(unsigned j=0;j<s.points.size();++j){
        const auto weight=density_weight(s.landing[static_cast<unsigned>(s.selected)],s.points[j],p);
        all=add(all,weight);if(s.viable[j])viable=add(viable,weight);
    }
    if(gt(all,0.f))s.coverage=div(viable,all);
}
}
