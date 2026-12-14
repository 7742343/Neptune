#pragma once
#include "launch_preview.hpp"
namespace neptune::business_read_cycle {
struct LaunchSearchRetention {
    std::uint32_t identity; //2C76F8
    std::uint64_t stamp; //2C7700
};
//610D0..61C23,including search-retention reset when outside modes1/2.
void display_trajectory_launch(LaunchPreviewContext&,LaunchSearchRetention&,
                               const std::uint8_t& ready_snapshot,std::int32_t language);
}
