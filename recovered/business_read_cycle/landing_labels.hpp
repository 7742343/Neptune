#pragma once
#include "landing_chart.hpp"
#include "../frame_reads/frame_reads.hpp"
namespace neptune::business_read_cycle {
struct LandingLabels {std::array<std::array<char16_t,128>,5> lines;}; //2C9FD0..2CA4D0
struct LandingLabelParameters {
    float two,radians,percent,half,horizontal_padding,vertical_padding,maximum_radius;
};
//[64F3F,6547D). Preserves original text buffers, sparse line slots, colors,
//lookup-only font measurement and selection phase/ready clearing policy.
void draw_landing_labels(LandingLabels&,const LandingChart&,const LandingSolution&,
    const LandingCandidates&,frame_reads::Selection&,std::int8_t retained_kind,
    std::uint32_t language,std::uint32_t target_color,const render_metrics::State&,
    const LandingLabelParameters&,font::FontCache&,draw::Writer&);
}
