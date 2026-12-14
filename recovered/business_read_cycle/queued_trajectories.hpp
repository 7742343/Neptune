#pragma once
#include "trajectory_slots.hpp"
#include "trajectory_draw.hpp"
#include "../config_defaults/config_defaults.hpp"
namespace neptune::business_read_cycle::trajectory {
Parameters parameters_from_request(const Request&); //77018
void initialize_slot(Slot&,geometry::HitContext&,geometry::OcclusionContext&); //74C7C
//7562C ->74EDC. Initialized results persist in the same four launch slots.
void display_slots(Slots&,float now,std::uint32_t path_color,float thickness,
    float radius,std::uint32_t hit_color,std::uint8_t latest_only,
    draw::Writer&,const AimProjectionContext&,geometry::HitContext&,geometry::OcclusionContext&);
//62D9F..62ED1, including the disabled clear path. incoming_scale is XMM3.
void output_queued(Slots&,const config::Storage&,float now,float incoming_scale,
    draw::Writer&,const AimProjectionContext&,geometry::HitContext&,geometry::OcclusionContext&);
}
