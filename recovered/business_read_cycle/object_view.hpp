#pragma once
#include "object_reads.hpp"
#include "../config_defaults/config_defaults.hpp"
namespace neptune::business_read_cycle {
struct ObjectViewState {
    std::array<float,3> origin; //287770..28777C
    float smoothed_height; //2A6764
    std::uint16_t control_value; //2A6768
};
struct ObjectViewScratch {std::array<float,12> transform;}; //54A28 RBP+1430
// [55F56,5622C), before camera projection/global movement derivation.
void object_view(const business::FrameEntry&,ObjectState&,ObjectViewState&,ObjectViewScratch&,
                 const frame_results::Outputs&,const config::Storage&);
void object_view(business::FrameEntryView,ObjectState&,ObjectViewState&,ObjectViewScratch&,
                 const frame_results::Outputs&,const config::Storage&);
}
