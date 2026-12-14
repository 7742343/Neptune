#include "actor_body_samples_probe.cpp"
#include "actor_body_occlusion.hpp"
extern "C" __declspec(dllexport) void actor_body_occlusion_probe(const void* input,void* output,void* image,void* first,void* second,void* const* apis,unsigned csr){
    SampleInput in;Q::ActorBodyPolygons o;std::memcpy(&in,input,sizeof(in));std::memcpy(&o,output,sizeof(o));
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);const auto write=[&](std::uint32_t r,const void* p,std::size_t n){std::memcpy(base+r,p,n);};
        write(0x287740,in.base.right.data(),12);write(0x2876e0,in.base.camera.data(),12);write(0x287700,in.base.projection.matrix.data(),64);
        write(0x2876ec,&in.base.projection.x_scale,4);write(0x2876fc,&in.base.projection.y_scale,4);write(0x2e8e68,&in.base.metrics,sizeof(in.base.metrics));
        write(0x287770,in.origin.data(),12);write(0x2a49e0,in.scene_origin.data(),12);write(0x2a49c0,in.gates.data(),3);
        reinterpret_cast<void(*)(const void*,float,const void*,void*,const void*)>(base+0x3ed60)(&in.base.actor,in.base.major,in.observer.data(),o.data(),in.base.translation.data());
    }else{
        neptune::frame_results::Outputs camera{};std::memcpy(camera.position.data(),in.base.camera.data(),12);Q::ProjectionDerived derived{};derived.basis[0]=in.base.right;
        G::Publication publication{};publication.origin=in.scene_origin;publication.enabled=in.gates[0];publication.ready=in.gates[2];
        G::ScenePair scenes{};scenes.scenes={first,second};G::OcclusionApi api{reinterpret_cast<G::Occluded>(apis[0]),reinterpret_cast<G::OccludedPacket>(apis[1]),reinterpret_cast<G::OccludedPacket>(apis[2]),reinterpret_cast<G::OccludedPacket>(apis[3])};
        G::OcclusionContext geometry{publication,in.gates[1],scenes,api};Q::ActorVisibilityContext visibility{in.base.projection,derived,camera,in.base.metrics,in.origin,geometry};
        Q::build_actor_body_polygons(in.base.actor,in.base.major,in.observer,o,in.base.translation,visibility);
    }
    _mm_setcsr(old);std::memcpy(output,&o,sizeof(o));
}
