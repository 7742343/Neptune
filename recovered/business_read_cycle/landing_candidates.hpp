#pragma once
#include <array>
#include <cstdint>
namespace neptune::business_read_cycle {
using LandingPoint=std::array<float,3>;
struct LandingSolution {float yaw,pitch,time;};
struct LandingCandidates {
    std::array<LandingPoint,101> points; //2C8830
    std::array<std::uint8_t,101> valid,collided; //2C8CF0 /2C8D60
    std::array<float,101> pitch,yaw,time,weight; //2C8DD0 /2C8F70 /2C9110 /2C92B0
    std::array<LandingPoint,101> landing; //2C9450
    std::array<float,101> distance; //2C9910
    std::array<std::uint8_t,101> occluded,viable; //2C9AB0 /2C9B20
    LandingSolution solution; //2C9B88
    std::int32_t selected; //2C9B94
    std::array<LandingPoint,16> body; //2C9BA0
    std::int32_t viable_count;float coverage; //2C9C60 /2C9C64
};
// The two original callbacks have identical acceptance but distinct state.
void keep_landing_solution(LandingSolution&,float pitch,float time); //3363C/33664
//[63E6A,63FCF): six rings and their center, exactly101 points. Radius comes
//from rbp+18. The full turn is the immutable177A88 value stored at57011.
void seed_landing_candidates(LandingCandidates&,const LandingPoint&,float radius);
struct LandingRankParameters {
    float one,medium,quarter,limit; //rbp-7C /-18 /-08 /+60
};
//[64707,64A34): weighted density selection, unobstructed fallback and ratio.
//best_score is the caller's existing rbp+74 and is only written on improvement.
void rank_landing_candidates(LandingCandidates&,float& best_score,const LandingRankParameters&);
}
