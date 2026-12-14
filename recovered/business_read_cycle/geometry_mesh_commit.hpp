#pragma once
#include "geometry_mesh_updates.hpp"
namespace neptune::business_read_cycle::geometry {
struct RetiredMesh {void* payload;void* geometry;};
struct RetiredMeshes {RetiredMesh *begin,*end,*capacity;};
static_assert(sizeof(RetiredMesh)==16 && sizeof(RetiredMeshes)==24);
void append_retired_mesh(RetiredMeshes&,RetiredMesh,const Memory&); //20610
struct MeshCommitApi {MeshBuildApi build;void(*detach)(void*,std::uint32_t);};
bool bind_mesh_commit(MeshCommitApi&) noexcept;
//2CA70..2CEB7 /30578..309BF, including nested shape/body consumers.
//Caller holds the original scene lock. Old payloads/geometry are retained until
//the worker's later cleanup stage, never released during live buffer rebinding.
void commit_geometry_mesh_updates(Table& meshes,const Table& shapes,const Table& bodies,
    const MeshUpdates&,RetiredMeshes&,void* device,std::uint64_t now,
    const Memory& nodes,const Memory& payloads,const MeshCommitApi&);
}
