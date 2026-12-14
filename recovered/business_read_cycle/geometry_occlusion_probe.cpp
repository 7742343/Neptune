// Verification-only input/output adapter. No original bytes enter production.
#include "geometry_occlusion.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace G=neptune::business_read_cycle::geometry;
extern "C" __declspec(dllexport) void geometry_occlusion_probe(std::uint32_t mode,std::uint8_t* data,
    void* first,void* second,void* const* api,unsigned csr){
    std::array<float,3> from,origin;std::array<float,384> points;
    std::memcpy(from.data(),data,12);std::memcpy(points.data(),data+16,1536);std::memcpy(origin.data(),data+1552,12);
    alignas(64) std::array<std::int32_t,16> valid;alignas(64) std::array<std::uint32_t,384> rays;
    std::memcpy(valid.data(),data+1600,64);std::memcpy(rays.data(),data+1664,1536);
    std::uint32_t choice;std::uint64_t result;std::memcpy(&choice,data+1568,4);std::memcpy(&result,data+3200,8);
    G::ScenePair scenes{};scenes.scenes={first,second};
    G::OcclusionApi functions{reinterpret_cast<G::Occluded>(api[0]),reinterpret_cast<G::OccludedPacket>(api[1]),reinterpret_cast<G::OccludedPacket>(api[2]),reinterpret_cast<G::OccludedPacket>(api[3])};
    G::Publication publication{};publication.origin=origin;publication.enabled=data[1564];publication.ready=data[1566];
    G::OcclusionContext c{publication,data[1565],scenes,functions};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(mode==0){G::RayHit ray;std::memcpy(&ray,rays.data(),96);G::occlude_one(from.data(),points.data(),ray,choice!=0,scenes,functions.one,origin);std::memcpy(rays.data(),&ray,96);}
    else if(mode==1){G::RayPacket<4> ray;std::memcpy(&ray,rays.data(),384);G::occlude_four(from.data(),points.data(),valid.data(),ray,choice!=0,scenes,functions.four,origin);std::memcpy(rays.data(),&ray,384);}
    else if(mode==2){G::RayPacket<8> ray;std::memcpy(&ray,rays.data(),768);G::occlude_eight(from.data(),points.data(),valid.data(),ray,choice!=0,scenes,functions.eight,origin);std::memcpy(rays.data(),&ray,768);}
    else if(mode==3){G::RayPacket<16> ray;std::memcpy(&ray,rays.data(),1536);G::occlude_sixteen(from.data(),points.data(),valid.data(),ray,choice!=0,scenes,functions.sixteen,origin);std::memcpy(rays.data(),&ray,1536);}
    else result=G::occlusion_mask(from.data(),points.data(),static_cast<std::int8_t>(data[1567]),c);
    const auto after=_mm_getcsr();_mm_setcsr(old);
    std::memcpy(data+1600,valid.data(),64);std::memcpy(data+1664,rays.data(),1536);std::memcpy(data+3200,&result,8);std::memcpy(data+3208,&after,4);
}
