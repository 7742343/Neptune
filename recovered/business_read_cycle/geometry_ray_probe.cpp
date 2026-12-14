#include "geometry_ray.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace G=neptune::business_read_cycle::geometry;
extern "C" __declspec(dllexport) void geometry_ray_probe(unsigned mode,std::uint8_t* packet,void* first,void* second,void* engine,unsigned mxcsr){
    std::array<float,3> start,end,origin;G::RayHit ray;std::array<std::uint32_t,1024> indices;std::uint32_t count,result,choice;
    std::memcpy(start.data(),packet,12);std::memcpy(end.data(),packet+12,12);std::memcpy(origin.data(),packet+24,12);std::memcpy(&ray,packet+48,96);
    std::memcpy(indices.data(),packet+144,4096);std::memcpy(&count,packet+4240,4);std::memcpy(&result,packet+4244,4);std::memcpy(&choice,packet+4248,4);
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    if(mode==0)result=G::prepare_ray(start.data(),end.data(),ray,origin);
    else if(mode==1){G::ScenePair scenes{};scenes.scenes={first,second};G::raycast(start.data(),end.data(),ray,choice!=0,scenes,reinterpret_cast<G::Intersect>(engine),origin);}
    else result=G::sample_indices(indices.data(),count);
    _mm_setcsr(previous);std::memcpy(packet+48,&ray,96);std::memcpy(packet+4244,&result,4);
}
