#pragma once
#include "landing_evaluation.hpp"
namespace neptune::business_read_cycle {
//Continuous[63E6A,64A34). Seed is raised by the preceding draw stage;
//target is that same result's unraised_point. Neither is reconstructed by
//subtracting elevation after rounding. The caller owns the branch at63E40.
void select_landing_candidates(LandingCandidates&,const LandingPoint& seed,
    const LandingPoint& target,float radius,const LandingEvaluationParameters&,
    float& best_score,const LandingRankParameters&,geometry::HitContext&,
    geometry::OcclusionContext&);
}
