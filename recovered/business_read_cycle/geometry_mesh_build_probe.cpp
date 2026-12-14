#include "geometry_mesh_build.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace G=neptune::business_read_cycle::geometry;
extern "C" __declspec(dllexport) unsigned geometry_mesh_build_bind(const char* directory,G::MeshBuildApi* out){
    const auto loaded=neptune::embree_runtime::load_checked(directory);
    return loaded.ready&&G::bind_mesh_build(*out)?1u:0u;
}
extern "C" __declspec(dllexport) void geometry_mesh_build_probe(G::Mesh* mesh,G::Shape* shape,unsigned type,void* device,std::uint64_t now,const G::MeshBuildApi* api){
    G::create_geometry_mesh(*mesh,*shape,type,device,now,*api);
}
extern "C" __declspec(dllexport) void geometry_mesh_query_probe(void* scene,const float* from,const float* to,std::uint32_t* words){
    G::Intersect intersect=nullptr;G::OcclusionApi occlusion{};
    if(!neptune::embree_runtime::bind_queries(intersect,occlusion))return;
    G::ScenePair pair{};pair.scenes={scene,scene};G::RayHit ray{};
    G::raycast(from,to,ray,false,pair,intersect,{0,0,0});std::memcpy(words,ray.words.data(),96);
}
