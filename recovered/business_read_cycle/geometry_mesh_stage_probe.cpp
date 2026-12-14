#include "geometry_mesh_stage.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace G=neptune::business_read_cycle::geometry;
extern "C" __declspec(dllexport) unsigned geometry_mesh_stage_bind(const char* directory,G::MeshBuildApi* api){
    return neptune::embree_runtime::load_checked(directory).ready&&G::bind_mesh_build(*api)?1u:0u;
}
extern "C" __declspec(dllexport) void geometry_mesh_stage_probe(G::Table* t,G::GeometryKeys* missing,G::MeshUpdates* updates,void* device,std::uint64_t now,const G::Memory* nodes,const G::Memory* payloads,const G::MeshBuildApi* api){
    G::prepare_geometry_meshes({t[0],t[1],t[2],t[3]},*missing,*updates,device,now,*nodes,*payloads,*api);
}
extern "C" __declspec(dllexport) void geometry_mesh_stage_query(void* scene,const float* from,const float* to,std::uint32_t* words){
    G::Intersect intersect=nullptr;G::OcclusionApi occlusion{};if(!neptune::embree_runtime::bind_queries(intersect,occlusion))return;
    G::ScenePair pair{};pair.scenes={scene,scene};G::RayHit ray{};G::raycast(from,to,ray,false,pair,intersect,{0,0,0});std::memcpy(words,ray.words.data(),96);
}
