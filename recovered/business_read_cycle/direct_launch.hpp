#pragma once
#include "aim_activation.hpp"
namespace neptune::business_read_cycle {
struct LaunchPitchRange {float highest,lowest,high_time,low_time;}; //2C5C30..3F
struct DirectLaunchState {
    LaunchPitchRange solutions;
    float scalar; //2A7620, angular tolerance then projected radius
    std::uint8_t expired; //2A7625
    AimVector velocity; //2A7630..38; later reused for displayed distances
};
struct DirectLaunchFrame {
    std::uint8_t controller_used; //RBP+6690, distinct from incoming R14B
    AimVector origin,target,endpoint; //RBP+0,+100,+1D0
    float time,limit; //XMM9/XMM12 at5FC58
};
struct DirectLaunchContext {
    DirectLaunchState& state;
    DirectLaunchFrame& local;
    AimActivationContext& activation;
    const SelectedProjectionState& selected;
};
void keep_launch_extrema(LaunchPitchRange&,float pitch,float time); //333F4
//5F2C7 gate and5F53B..5FC58; false routes directly to5F38F.
//On false, only retained_horizontal and frame controller_used are changed.
bool prepare_direct_launch(DirectLaunchContext&);
struct DirectLaunchDisplayState {std::array<char16_t,256> text;}; //2A7650
//5FC58..60342. Receives the unchanged frame-local target XY when no actor exists.
void display_direct_launch(DirectLaunchContext&,DirectLaunchDisplayState&,std::int32_t language);
}
