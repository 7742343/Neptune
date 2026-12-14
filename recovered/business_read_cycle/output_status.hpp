#pragma once
#include "actor_draw.hpp"
#include "actor_projection.hpp"
#include "actor_selection.hpp"
#include "direct_launch.hpp"
namespace neptune::business_read_cycle {
struct OutputStatusParameters {
    float line_scale,half,observer_scale,edge_scale,top_margin,top_fraction;
    //RBP+6C,RBP-58,incomingXMM14,RBP-60,RBP-10,RBP-54
};
struct OutputStatusContext {
    const render_metrics::State& metrics;
    const config::Storage& options;
    const ActorSelectionState& selection;
    const ActorProjectionState& projection;
    const ActorDrawState& actors;
    web_radar_producer::Context& lookup;
    font::FontCache& fonts;
    DirectLaunchDisplayState& scratch; //same2A7650 owner as direct-launch display
    const char16_t*& label; //2A75C0
    const std::uint32_t& language;
    const std::int64_t &ticks,&clock_divisor;
    draw::Writer& writer;
};
//65F9C..65FC7, publishing actual final selection and the trigger cooldown clock.
void publish_output_aim(ActorState&,const ActorAimState&,AimActivationState&,
                        const AimActivationFrame&,const frame_reads::Timing&);
//65FC7..66BBF normal local path.66754's already-identified trial limitation
//is intentionally omitted; original normal continuation66A26 is preserved.
void draw_output_status(OutputStatusContext&,const OutputStatusParameters&);
}
