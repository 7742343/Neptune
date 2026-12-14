#pragma once
#include "projectile_geometry.hpp"
#include <cstddef>
struct ProjectileGeometryPacket {
    std::array<float,3> first,second,hit,normal,origin;
    float distance;
    std::array<float,3> camera;
    std::uint32_t flags;
    neptune::business_read_cycle::ProjectionState projection;
    neptune::render_metrics::State metrics;
    neptune::draw::Point screen[2];
    std::uint32_t options,result,mxcsr;
};
static_assert(sizeof(ProjectileGeometryPacket)==236&&offsetof(ProjectileGeometryPacket,projection)==80&&offsetof(ProjectileGeometryPacket,metrics)==152&&offsetof(ProjectileGeometryPacket,screen)==208);
