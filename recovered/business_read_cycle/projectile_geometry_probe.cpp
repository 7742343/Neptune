#include "projectile_geometry_probe.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace scene_geometry=neptune::business_read_cycle::geometry;
using namespace neptune::business_read_cycle;
extern "C" __declspec(dllexport) void projectile_geometry_probe(unsigned mode,ProjectileGeometryPacket& p,void* scene0,void* scene1,scene_geometry::Intersect intersect,scene_geometry::GeometryTransform transform,unsigned mxcsr){
    neptune::frame_results::Outputs camera{};std::memcpy(camera.position.data(),p.camera.data(),12);
    scene_geometry::Publication publication{};publication.enabled=p.flags&1;publication.ready=p.flags&4;publication.origin=p.origin;
    std::uint8_t valid=p.flags&2;scene_geometry::ScenePair scenes{{scene0,scene1},{}};scene_geometry::HitContext c{publication,valid,scenes,intersect,transform};
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    if(mode==0)tangent_basis(p.first.data(),p.hit.data(),p.normal.data());
    else if(mode==1)p.result=project_segment(p.first.data(),p.second.data(),p.screen[0],p.screen[1],camera,p.projection,p.metrics);
    else p.result=scene_geometry::segment_hit(p.first.data(),p.second.data(),p.options&1?p.hit.data():nullptr,p.options&2?p.normal.data():nullptr,p.options&4?&p.distance:nullptr,c);
    p.mxcsr=_mm_getcsr();_mm_setcsr(previous);
}
