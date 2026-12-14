#pragma once
#include "landing_candidates.hpp"
#include "../draw_commands/draw_commands.hpp"
#include "../render_metrics/render_metrics.hpp"
namespace neptune::business_read_cycle {
struct LandingChart {
    float extent; //2C9C68
    draw::Point center,text; //2C9C70 /78
    float line_step,point_radius; //2C9C80 /84
    std::array<float,6> rings; //2C9C88
    std::array<draw::Point,101> points; //2C9CA0
};
struct LandingChartParameters {
    float offset,half,maximum_radius,text_gap,cross_stroke; //+118/-58/+6C/-28/-74
};
//[64A34,64F3F): original plot, colors, chosen cross and2C8824 solution.
//The latter is separate from LandingCandidates::solution at2C9B88.
void draw_landing_chart(LandingChart&,LandingSolution&,const LandingCandidates&,
    const render_metrics::State&,const LandingChartParameters&,draw::Writer&);
}
