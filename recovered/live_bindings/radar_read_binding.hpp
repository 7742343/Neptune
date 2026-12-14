#pragma once
#include "../web_radar/web_radar.hpp"
#include "../frame_reads/frame_reads.hpp"

namespace neptune::live_bindings {
// The app assembly must construct this after its stable WebRadar/frame owners.
// Both original 2A5D0F consumers read the real worker-published byte directly.
class RadarReads {
public:
    RadarReads(web_radar::State& radar,frame_reads::State& frame) noexcept
        :radar_(radar),frame_(frame){frame_.chains.bind_availability(radar_.connected);}
    RadarReads(const RadarReads&)=delete;
    RadarReads& operator=(const RadarReads&)=delete;
    bool same_owner() const noexcept{return frame_.chains.available_source==&radar_.connected;}
private:
    web_radar::State& radar_;
    frame_reads::State& frame_;
};
}
