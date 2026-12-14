#include "geometry_shape_update.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace G=neptune::business_read_cycle::geometry;

extern "C" __declspec(dllexport) unsigned geometry_shape_update_bind(const char* directory,G::ShapeUpdateApi* update,G::WorkerCleanupApi* cleanup){
    return neptune::embree_runtime::load_checked(directory).ready&&G::bind_shape_update(*update)&&G::bind_worker_cleanup(*cleanup)?1u:0u;
}
extern "C" __declspec(dllexport) void geometry_shape_update_probe(std::uint8_t* base,std::uint32_t mode,void* scene,const G::Memory* memory,const G::ShapeUpdateApi* update,const G::WorkerCleanupApi* cleanup){
    auto& cache=*reinterpret_cast<G::Cache*>(base);auto* t=reinterpret_cast<G::Table*>(base);
    auto& empty=*reinterpret_cast<G::GeometryWords*>(base+384);auto& meshes=*reinterpret_cast<G::RetiredMeshPayloads*>(base+416);
    auto& instances=*reinterpret_cast<G::GeometryWords*>(base+448);auto& buffers=*reinterpret_cast<G::RetiredMeshes*>(base+480);
    auto& detached=*reinterpret_cast<G::DetachedInstances*>(base+512);
    if(mode==0)G::apply_geometry_shape_updates(t[4],cache,empty,meshes,*memory,*update);
    else if(mode==1)G::detach_geometry_instances(detached,scene,instances,*memory,*cleanup);
    else G::finish_geometry_cache_update(cache,t[4],t[5],instances,meshes,buffers,*memory,*memory,*cleanup);
}
extern "C" __declspec(dllexport) void geometry_shape_update_query(void* scene,const float* from,const float* to,std::uint32_t* words){
    G::Intersect intersect=nullptr;G::OcclusionApi occlusion{};if(!neptune::embree_runtime::bind_queries(intersect,occlusion))return;
    G::ScenePair pair{};pair.scenes={scene,scene};G::RayHit ray{};G::raycast(from,to,ray,false,pair,intersect,{0,0,0});std::memcpy(words,ray.words.data(),96);
}
