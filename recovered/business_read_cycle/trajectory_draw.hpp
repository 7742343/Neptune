#pragma once
#include "trajectory.hpp"
#include "aim_support.hpp"
namespace neptune::business_read_cycle::trajectory {
//75270, original collision rings/crosses. All arrays share their frame owner.
void draw_hits(const Vector* points,const Vector* first,const Vector* second,
               std::int32_t count,const float* times,float start,float end,
               std::uint32_t color,float thickness,float radius,std::uint8_t latest_only,
               draw::Writer&,const AimProjectionContext&);
}
