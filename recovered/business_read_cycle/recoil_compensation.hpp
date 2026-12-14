#pragma once
#include "direct_launch.hpp"
namespace neptune::business_read_cycle {
struct RecoilCompensationState {
    AimVector previous; //20ADA4/8/AC, original10000 sentinel
    float vertical_remainder,horizontal_remainder; //2C77C4/C8
    std::int64_t jitter_stamp; //2C77D0
    draw::Point jitter_current,jitter_previous;float jitter_angle; //2C77D8/E0/E8
    draw::Point jitter_applied; //2C77F0/F4
};
//6296B..62D9F. scalars aliases PrimaryTaskStage::previous_scalars2876D0/D4;
//pending movement, seed and controller-used flag retain their existing owners.
void update_recoil_compensation(DirectLaunchContext&,RecoilCompensationState&,
                                const std::array<float,2>& scalars);
}
