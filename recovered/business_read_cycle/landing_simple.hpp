#pragma once
#include "landing_candidates.hpp"
#include "aim_support.hpp"
namespace neptune::business_read_cycle {
struct LandingSimpleParameters {
    LandingPoint origin;
    float one,quarter,half,two,radians,percent,text_fraction,cross_radius;
};
struct LandingSimpleContext {
    LandingSolution& solution;frame_reads::Selection& selection;
    const AimProjectionContext& projection;const std::uint32_t& language;
    const char16_t*& label;draw::Writer& writer;
};
//[654A8,65999/659A0). The common63E40 branch has already reset solution.pitch.
//Mutates the raised target by the original60-unit direction extension.
void draw_simple_landing(LandingPoint&,std::uint32_t target_color,
    const LandingSimpleParameters&,LandingSimpleContext&);
}
