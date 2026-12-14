#pragma once
#include "landing_stage.hpp"
#include "landing_labels.hpp"
#include "landing_simple.hpp"
#include "landing_help.hpp"
namespace neptune::business_read_cycle {
struct LandingFlowContext {
    LandingCandidates& candidates;
    LandingSolution& solution;
    LandingChart& chart;
    LandingLabels& labels;
    frame_reads::Selection& selection;
    const std::int8_t& retained_kind;
    const std::uint8_t& detailed; //configuration2A619A
    const std::uint32_t& language;
    const char16_t*& last_message;
    const AimProjectionContext& projection;
    font::FontCache& fonts;
    draw::Writer& writer;
    geometry::HitContext& hit;
    geometry::OcclusionContext& occlusion;
};
// Continuous [63E40,65B5C). Immutable values are recovered from54A28's
// actual initializers. Best-score remains caller-owned RBP+74, initially-1.
// The simple branch changes the raised point; detailed collision/body checks
// retain the unraised coordinates from63C1C, never subtract rounded elevation.
void landing_flow(LandingPoint& raised,const LandingPoint& unraised,const LandingPoint& origin,
    std::uint32_t color,float& best_score,LandingFlowContext&);
}
