#pragma once
#include "geometry_mesh_updates.hpp"
#include "geometry_shape_publish.hpp"
namespace neptune::business_read_cycle::geometry {
struct GeometryKeys {std::uint64_t *begin,*end,*capacity;};
void append_geometry_key(GeometryKeys&,std::uint64_t,const Memory&);
struct MeshStageTables {Table& meshes;Table& published_shapes;Table& pending_shapes;Table& scheduled;};
//2BD74..2C60D /2F893..3012C, excluding boundary diagnostics/yields.
//Builds/reuses meshes, schedules changed payloads, fixes forward mesh references,
//then publishes new shapes. Existing shapes remain for the later update stage.
void prepare_geometry_meshes(MeshStageTables,GeometryKeys& missing,MeshUpdates&,
    void* device,std::uint64_t now,const Memory& nodes,const Memory& payloads,const MeshBuildApi&);
}
