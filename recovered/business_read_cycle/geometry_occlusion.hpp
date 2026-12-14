#pragma once
#include "geometry_publication.hpp"
namespace neptune::business_read_cycle::geometry {
// The original 1590 loader binds rtcOccluded1/4/8/16 at 2875E8/F0/F8/7600.
// Packet widths are not interchangeable with a series of scalar ray calls.
using Occluded=void(*)(void*,RayHit*,IntersectArguments*);
using OccludedPacket=void(*)(const std::int32_t*,void*,void*,IntersectArguments*);
struct OcclusionApi {Occluded one;OccludedPacket four,eight,sixteen;};
template<std::size_t N> struct alignas(4*N) RayPacket {
    std::array<std::uint32_t,24*N> words;
};
struct OcclusionContext {
    const Publication& publication;
    const std::uint8_t& world_valid;
    ScenePair& scenes;
    const OcclusionApi& api;
};
void occlude_one(const float*,const float*,RayHit&,bool,ScenePair&,Occluded,
                 const std::array<float,3>&); //256CC
void occlude_four(const float*,const float*,std::int32_t*,RayPacket<4>&,bool,
                  ScenePair&,OccludedPacket,const std::array<float,3>&); //258A8/1FC40
void occlude_eight(const float*,const float*,std::int32_t*,RayPacket<8>&,bool,
                   ScenePair&,OccludedPacket,const std::array<float,3>&); //258E0/1FE50
void occlude_sixteen(const float*,const float*,std::int32_t*,RayPacket<16>&,bool,
                     ScenePair&,OccludedPacket,const std::array<float,3>&); //25694/20070
//291C4. Original callers provide 0..127 points. Bit indices wrap modulo 64.
std::uint64_t occlusion_mask(const float*,const float*,std::int8_t,OcclusionContext&);
}
