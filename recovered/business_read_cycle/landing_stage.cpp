#include "landing_stage.hpp"
namespace neptune::business_read_cycle {
void select_landing_candidates(LandingCandidates& state,const LandingPoint& seed,
    const LandingPoint& target,float radius,const LandingEvaluationParameters& evaluation,
    float& best_score,const LandingRankParameters& ranking,geometry::HitContext& hit,
    geometry::OcclusionContext& occlusion){
    seed_landing_candidates(state,seed,radius);
    evaluate_landing_candidates(state,target,radius,evaluation,hit,occlusion);
    rank_landing_candidates(state,best_score,ranking);
}
}
