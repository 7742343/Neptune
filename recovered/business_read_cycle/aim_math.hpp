#pragma once
#include "aim_target_points.hpp"
#include "actor_body_occlusion.hpp"
namespace neptune::business_read_cycle {
// F4FB0 -> F5BF0, including original packed-lane polynomial and sign-bit OR.
std::array<float,4> aim_arctangent(const std::array<float,4>&);
float aim_arctangent(float);
draw::Point angular_displacement(const AimVector&,const AimVector&,const AimVector& camera,const std::array<float,16>&); //4450
float segment_distance_squared(draw::Point,draw::Point,draw::Point); //45574
struct AimCapsuleContext {
    const AimVector& translation;
    const AimVector& origin;
    const std::array<float,16>& matrix;
    const std::uint8_t& shrink;
    const float& radius_adjustment;
    float& best_score;
};
void score_aim_capsule(AimCapsuleContext&,const AimVector&,const AimVector&,float,const BodyPolygon&); //368F8
bool score_aim_body(const AimVector& origin,const std::array<float,16>&,float adjustment,const Actor&,const ActorBodyPolygons&,const AimVector& translation,float head_scale,float* score,std::uint8_t shrink); //44E08
std::uint32_t random_between(std::uint32_t& seed,std::uint32_t low,std::uint32_t high); //B4E14, shares B4E40 seed
}
