#pragma once
#include "aim_activation.hpp"
namespace neptune::business_read_cycle {
struct OutputControlState {
    std::uint8_t delayed;std::int64_t delayed_since; //2A7644 /2A7648
    std::uint8_t fire_down; //2CA4E9
    std::uint8_t sequence_right_down,sequence_left_down,sequence_left_up,sequence_right_up; //2CA4EA..ED
    std::int64_t changed_at,interval; //2CA4F0/F8
};
struct OutputControlContext {
    OutputControlState& state;
    AimActivationFlags& flags;
    AimControllerContext& common;
    const std::uint8_t& ready_snapshot; //canonical FrameEntry2A66C0, not ObjectState storage
    ui::interaction::Keys& keys;
};
enum class OutputControlRoute:std::uint32_t {resume_56386=0x56386,tail_6715c=0x6715c};
// [66DD4,6715C). Actual driver wrappers, key short-circuit order, pending
// movement and shared random generator. Both original exits retain R12D=1.
OutputControlRoute output_controls(std::uint8_t controller_used,OutputControlContext&);
}
