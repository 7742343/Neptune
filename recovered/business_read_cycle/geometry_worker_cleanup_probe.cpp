#include "geometry_worker_cleanup.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace G=neptune::business_read_cycle::geometry;
extern "C" __declspec(dllexport) unsigned geometry_worker_cleanup_bind(const char* directory,G::WorkerCleanupApi* api){
    return neptune::embree_runtime::load_checked(directory).ready&&G::bind_worker_cleanup(*api)?1u:0u;
}
extern "C" __declspec(dllexport) void geometry_worker_cleanup_probe(G::Cache* cache,G::Table* expiry,void* scene,SRWLOCK* lock,const G::Memory* nodes,const G::Memory* payloads,const G::WorkerCleanupApi* api){
    G::cleanup_geometry_worker(*cache,expiry[0],expiry[1],scene,*lock,*nodes,*payloads,*api);
}
extern "C" __declspec(dllexport) void geometry_worker_cleanup_query(void* scene,const float* from,const float* to,std::uint32_t* words){
    G::Intersect intersect=nullptr;G::OcclusionApi occlusion{};if(!neptune::embree_runtime::bind_queries(intersect,occlusion))return;
    G::ScenePair pair{};pair.scenes={scene,scene};G::RayHit ray{};G::raycast(from,to,ray,false,pair,intersect,{0,0,0});std::memcpy(words,ray.words.data(),96);
}
