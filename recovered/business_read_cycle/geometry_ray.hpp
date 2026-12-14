#pragma once
#include <array>
#include <cstdint>
#include <windows.h>
namespace neptune::business_read_cycle::geometry {
// Original Embree 4.3.3 target uses one instance level with instance arrays.
// Keep the entire original 0x60-byte caller buffer, including retained words.
struct alignas(16) RayHit {std::array<std::uint32_t,24> words;};
struct QueryContext {std::uint32_t instance,instance_primitive;};
struct IntersectArguments {
    std::uint32_t flags,features;QueryContext* context;
    void* filter;void* intersect;
};
static_assert(sizeof(RayHit)==96&&sizeof(IntersectArguments)==32);
struct ScenePair {std::array<void*,2> scenes{};std::array<SRWLOCK,2> locks{};}; //2A4978/80,2A4988/90
using Intersect=void(*)(void*,RayHit*,IntersectArguments*); //original loaded rtcIntersect1
bool prepare_ray(const float* start,const float* end,RayHit&,const std::array<float,3>& origin); //30FDC
void raycast(const float* start,const float* end,RayHit&,bool second,ScenePair&,
             Intersect,const std::array<float,3>& origin); //257C4, actual native API/lock calls
std::uint32_t sample_indices(const std::uint32_t*,std::uint32_t); //23570
}
