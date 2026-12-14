#pragma once
#include "../font_cache/font_cache.hpp"
#include "../draw_commands/draw_commands.hpp"
#include "../render_metrics/render_metrics.hpp"
namespace neptune::business_read_cycle {
struct LandingHelpParameters {
    float text_fraction,line_offset,half,horizontal_padding,vertical_padding,inset;
};
// [65999/659A0,65B5C). The enable byte is original configuration2A619A.
// The last-message pointer refers to the shared2A75C0 owner, not a copy.
void draw_landing_help(std::int8_t retained_kind,std::uint8_t detailed,
    std::uint32_t language,const LandingHelpParameters&,const render_metrics::State&,
    const char16_t*& last_message,font::FontCache&,draw::Writer&);
}
