#pragma once
#include "geometry_instance_publish.hpp"
namespace neptune::business_read_cycle::geometry {
struct InstancePrepareApi {
    void*(*new_geometry)(void*,std::uint32_t);
    void(*mask)(void*,std::uint32_t);
    void(*instance_scene)(void*,void*);
    void(*transform)(void*,std::uint32_t,std::uint32_t,const float*);
    void(*commit)(void*);
};
bool bind_instance_preparation(InstancePrepareApi&) noexcept;
struct InstancePrepareTables {Table& pending;Table& cached_shapes;Table& pending_shapes;Table& meshes;const Table& invalid_shapes;const Table& removed_pairs;};
//2C73B..2C9CF /3025C..304D4. New instance geometry uses the pending shape when
//present; otherwise the published shape. Invalid/missing consumers are erased.
void prepare_geometry_instance_handles(InstancePrepareTables,void* device,const Memory&,const InstancePrepareApi&);
}
