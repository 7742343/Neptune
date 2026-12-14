#pragma once
#include "launch_flow.hpp"
#include "queued_trajectories.hpp"
namespace neptune::business_read_cycle {
// Continuous [5F2C7,62ED1): enqueue and consume the same four slots.
// Both incoming edges to62D9F load2.7f (5DCF8 and62D95).
void launch_output(LaunchFlowContext&);
}
