#pragma once
#include "retained_target.hpp"
#include "aim_support.hpp"
namespace neptune::business_read_cycle {
struct RetainedDrawState {const char16_t* label=nullptr;}; //2A75C0
struct RetainedDrawView {
    const char16_t*& label;
    RetainedDrawView(RetainedDrawState& state):label(state.label){}
    RetainedDrawView(const char16_t*& shared):label(shared){}
};
struct RetainedDrawParameters {float elevation,stroke,text_gap;draw::Point screen_center;};
struct RetainedDrawContext {
    RetainedDrawView state;
    const frame_reads::Selection& selection;
    const std::uint32_t& language;
    const AimProjectionContext& projection;
    draw::Writer& writer;
};
std::uint32_t retained_target_color(const frame_reads::Selection&);
//[63BE0,63E40). False is original no-preview branch to65F7A. The position's
//Z elevation is frame-local, not a write to any persistent selected actor.
bool draw_retained_target(RetainedTargetPosition&,const RetainedDrawParameters&,RetainedDrawContext&);
}
