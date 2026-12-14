#include "geometry_mesh_commit.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace G=neptune::business_read_cycle::geometry;
extern "C" __declspec(dllexport) unsigned geometry_mesh_commit_bind(const char* directory,G::MeshCommitApi* api){
    return neptune::embree_runtime::load_checked(directory).ready&&G::bind_mesh_commit(*api)?1u:0u;
}
extern "C" __declspec(dllexport) void geometry_mesh_commit_probe(G::Table* tables,G::MeshUpdates* updates,G::RetiredMeshes* retired,void* device,std::uint64_t now,const G::Memory* nodes,const G::Memory* payloads,const G::MeshCommitApi* api){
    G::commit_geometry_mesh_updates(tables[0],tables[1],tables[2],*updates,*retired,device,now,*nodes,*payloads,*api);
}
extern "C" __declspec(dllexport) void geometry_mesh_commit_query(void* scene,const float* from,const float* to,std::uint32_t* words){
    G::Intersect intersect=nullptr;G::OcclusionApi occlusion{};if(!neptune::embree_runtime::bind_queries(intersect,occlusion))return;
    G::ScenePair pair{};pair.scenes={scene,scene};G::RayHit ray{};G::raycast(from,to,ray,false,pair,intersect,{0,0,0});std::memcpy(words,ray.words.data(),96);
}
