#pragma once
#include "geometry_cache.hpp"
namespace neptune::business_read_cycle::geometry {
std::pair<Mesh*,bool> mesh_entry(Table&,std::uint64_t,const Memory&); //21604+1FA84
struct MeshBuildApi {
    void*(*new_scene)(void*);
    void(*scene_flags)(void*,std::uint32_t);
    void(*scene_quality)(void*,std::uint32_t);
    void*(*new_geometry)(void*,std::uint32_t);
    void(*geometry_mask)(void*,std::uint32_t);
    void(*geometry_quality)(void*,std::uint32_t);
    void(*shared_buffer)(void*,std::uint32_t,std::uint32_t,std::uint32_t,const void*,std::size_t,std::size_t,std::size_t);
    void(*commit_geometry)(void*);
    std::uint32_t(*attach_geometry)(void*,void*);
    void(*commit_scene)(void*);
};
bool bind_mesh_build(MeshBuildApi&) noexcept;
//Native new-mesh branches. Takes ownership of the prepared payload and creates
//the original triangle/grid Embree geometry, buffers, scene flags and commits.
void create_geometry_mesh(Mesh&,Shape&,std::uint32_t type,void* device,
                          std::uint64_t now,const MeshBuildApi&);
}
