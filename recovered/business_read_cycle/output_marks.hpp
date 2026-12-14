#pragma once
#include "display_parameters.hpp"
namespace neptune::business_read_cycle {
struct OutputMarksContext {
    const frame_results::Outputs& camera;
    business::FrameEntryView entry;
    const ObjectState& object;
    const config::Storage& options;
    const render_metrics::State& metrics;
    const DisplayParameters& display;
    const float &center_x,&center_y;
    draw::Writer& writer;
};
// Complete[66BBF,66DD4): original crosshair and configured FOV circle.
void draw_output_marks(OutputMarksContext&);
}
