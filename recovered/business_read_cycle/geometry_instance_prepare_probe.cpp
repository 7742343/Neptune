#include "geometry_instance_prepare.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace G=neptune::business_read_cycle::geometry;
extern "C" __declspec(dllexport) unsigned geometry_instance_prepare_bind(const char* directory,G::InstancePrepareApi* api){
    return neptune::embree_runtime::load_checked(directory).ready&&G::bind_instance_preparation(*api)?1u:0u;
}
extern "C" __declspec(dllexport) void geometry_instance_prepare_probe(G::Table* t,void* device,const G::Memory* memory,const G::InstancePrepareApi* api){
    G::prepare_geometry_instance_handles({t[0],t[1],t[2],t[3],t[4],t[5]},device,*memory,*api);
}
extern "C" __declspec(dllexport) void geometry_instance_prepare_query(void* scene,const float* from,const float* to,std::uint32_t* words){
    G::Intersect intersect=nullptr;G::OcclusionApi occlusion{};if(!neptune::embree_runtime::bind_queries(intersect,occlusion))return;
    G::ScenePair pair{};pair.scenes={scene,scene};G::RayHit ray{};G::raycast(from,to,ray,false,pair,intersect,{0,0,0});std::memcpy(words,ray.words.data(),96);
}
