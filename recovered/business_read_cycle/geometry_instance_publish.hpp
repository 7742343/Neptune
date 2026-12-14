#pragma once
#include "geometry_instance_cache.hpp"
#include "geometry_mesh_build.hpp"
namespace neptune::business_read_cycle::geometry {
struct InstanceApi {
    void(*transform)(void*,std::uint32_t,std::uint32_t,const float*);
    void(*commit_geometry)(void*);
    std::uint32_t(*attach_geometry)(void*,void*);
    void(*commit_scene)(void*);
};
bool bind_instance_publication(InstanceApi&) noexcept;
//2D17E..2D26E /30C98..30D88. Caller owns the scene's exclusive lock.
//New instances already own the prepared Embree geometry. Existing instances
//update the cached pose/matrix; missing cached pairs are skipped unchanged.
void publish_geometry_instances(Table& pending,Table& cached,Table& bindings,
    void* scene,const Memory&,const InstanceApi&);
}
