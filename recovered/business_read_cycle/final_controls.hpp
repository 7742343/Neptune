#pragma once
#include "object_reads.hpp"
#include "../frame_reads/frame_reads.hpp"
#include "../config_defaults/config_defaults.hpp"
#include "../ui_interaction/ui_interaction.hpp"
namespace neptune::business_read_cycle {
struct FinalControlState {
    float distance_limit; //2C3F98
    std::uint32_t preferred_bone_mask; //20AD50
    float smoothing; //2A75BC
    std::uint8_t auto_fire; //2A7583
};
enum class FinalControlRoute:std::uint32_t {select_target=0x5e02a,after_aim=0x62d9f};
struct FinalControlDecision {FinalControlRoute route;bool held;};
// [5DCC3,5E02A). A blocked gate only clears vehicle_selected; the remaining
// persistent control values are retained. Keys is the actual shared input owner.
FinalControlDecision prepare_final_controls(FinalControlState&,std::uint8_t& vehicle_selected,
    const frame_reads::State&,const ObjectState&,const config::Storage&,ui::interaction::Keys&);
}
