#include "launch_output.hpp"
#include <bit>
namespace neptune::business_read_cycle {
void launch_output(LaunchFlowContext& c){
    launch_flow(c);
    auto& activation=c.preview.preparation.common.activation;
    auto& controller=activation.controller;
    const AimProjectionContext projection{controller.camera,controller.projection,controller.derived,controller.metrics};
    trajectory::output_queued(c.preview.slots,controller.options,
        std::bit_cast<float>(controller.frame.world.fallback_count),2.7f,
        activation.writer,projection,c.preview.hits,activation.geometry);
}
}
