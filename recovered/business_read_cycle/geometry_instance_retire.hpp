#pragma once
#include "geometry_instance_cache.hpp"
namespace neptune::business_read_cycle::geometry {
struct DetachedInstance {std::uint32_t id,padding;void* geometry;};
struct DetachedInstances {DetachedInstance *begin,*end,*capacity;};
static_assert(sizeof(DetachedInstance)==16&&sizeof(DetachedInstances)==24);
void append_detached_instance(DetachedInstances&,std::uint32_t,void*,const Memory&); //203B4 end insertion
//25458/25514. Payload ownership is retained in detached until the locked detach
//and subsequent unlocked release; removing the cache entry does not free it.
void retire_geometry_instance(Table& bindings,Table& bodies,Shape&,Link*& iterator,
    DetachedInstances&,std::array<std::uint64_t,3>& reasons,std::uint8_t reason,const Memory&);
struct InstanceRetirementTables {
    Table& bindings;Table& bodies;Table& shapes;Table& pending;
    const Table& invalid_shapes;const Table& removed_pairs;
};
//2AAF0..2ABBD +2C63A..2C73B /static equivalents. Original domain: types5/6.
void select_cached_geometry_instances(InstanceRetirementTables,DetachedInstances&,
    std::array<std::uint64_t,3>& reasons,bool full_refresh,std::uint64_t tick,
    const float* origin,float radius_squared,const Memory&);
}
