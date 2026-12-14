#pragma once
#include "landing_candidates.hpp"
#include "aim_support.hpp"
#include "projectile_geometry.hpp"
namespace neptune::business_read_cycle {
struct LandingEvaluationParameters {
    LandingPoint origin; //canonical selected projection2A7AA8
    float round_threshold,half,one,radians; //rbp-8 /-58 /-7C /-48
    float collision_offset,elevation,body_upper,body_radius; //+B8 /+70 /+1AC /+148
};
//[63FCF,64707): evaluate all101 actual candidate arcs, exact 16-point
//occlusion masks, first-scene hit/normal correction and retained field policy.
//target is the original pre-elevation target, held in XMM13/14/12 by63C1C.
void evaluate_landing_candidates(LandingCandidates&,const LandingPoint& target,float radius,
    const LandingEvaluationParameters&,geometry::HitContext&,geometry::OcclusionContext&);
}
