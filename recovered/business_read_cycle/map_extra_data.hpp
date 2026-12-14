#pragma once
#include <bit>
namespace neptune::business_read_cycle::map_data {
// Original RVA20BB28, five XYZ special map markers.
inline constexpr std::array<MapLandmark,5> special{{
    {std::bit_cast<float>(0x490d6748u),std::bit_cast<float>(0x47f70832u),std::bit_cast<float>(0x46c03129u)},
    {std::bit_cast<float>(0x490a1facu),std::bit_cast<float>(0x48bc3224u),std::bit_cast<float>(0x442d9333u)},
    {std::bit_cast<float>(0x48ae74dfu),std::bit_cast<float>(0x490c5b8fu),std::bit_cast<float>(0x44ad60a4u)},
    {std::bit_cast<float>(0x48888b61u),std::bit_cast<float>(0x48f0d346u),std::bit_cast<float>(0x44219148u)},
    {std::bit_cast<float>(0x48aa0adeu),std::bit_cast<float>(0x489a2836u),std::bit_cast<float>(0xc340a666u)},
}};
// Original RVA16F298; low/high resolution marker resource identities.
inline constexpr std::array<std::uint32_t,8> marker_icons{0x91b76450u,0xa3451aa1u,0xb4d2d0f2u,0xc6608743u,0x09febf67u,0x81647f72u,0xf8ca3f7du,0x702fff88u};
}
