#pragma once
#include "geometry_retirement.hpp"
#include "geometry_instance_retire.hpp"
#include "geometry_mesh_commit.hpp"
#include "geometry_worker_cleanup.hpp"
namespace neptune::business_read_cycle::geometry {
struct GeometryWords {std::uint64_t *begin,*end,*capacity;};
void append_geometry_word(GeometryWords&,std::uint64_t,const Memory&);
struct ShapeUpdateApi {void(*instance_scene)(void*,void*);void(*commit)(void*);};
bool bind_shape_update(ShapeUpdateApi&) noexcept;
// Caller holds the original exclusive scene lock. Missing new mesh keeps the
// previous binding; an empty old mesh is retired only after all changes apply.
void apply_geometry_shape_updates(Table& pending_shapes,Cache&,GeometryWords& empty_mesh_keys,
    RetiredMeshPayloads&,const Memory&,const ShapeUpdateApi&); //2CEB7..2D17E /309BF..30C98
void detach_geometry_instances(const DetachedInstances&,void* scene,GeometryWords& retired_instances,
    const Memory&,const WorkerCleanupApi&); //2CA26..2CA70 /3052B..30578
// After scene commit+unlock, release prior resources, clear pending shapes,
// merge new bodies, then remove shapes/meshes with no remaining consumers.
void finish_geometry_cache_update(Cache&,Table& pending_shapes,Table& pending_bodies,
    const GeometryWords& retired_instances,const RetiredMeshPayloads&,const RetiredMeshes&,
    const Memory& nodes,const Memory& payloads,const WorkerCleanupApi&); //2D280..2D3D9 /30D9A..30EF3
}
