// Only the test packet/schema is reused; production does not use a probe.
#include "actor_body_primitives_probe.cpp"
#include "actor_body_samples.hpp"
namespace G=Q::geometry;
namespace {
struct SampleInput {
    Input base;Q::BodyVector observer,origin,scene_origin;
    std::array<Q::BodyVector,24> world;std::array<neptune::draw::Point,24> screen;
    std::array<std::uint8_t,24> projected,visible;
    std::int32_t count;float tolerance;std::array<std::uint8_t,3> gates;
};
struct SampleOutput {Q::BodySamples samples;Q::BodyPolygon polygon;std::uint32_t csr;};
}
extern "C" __declspec(dllexport) unsigned actor_body_samples_schema(std::uint32_t* out){
    const std::uint32_t schema[]={sizeof(SampleInput),sizeof(SampleOutput),offsetof(SampleInput,base),offsetof(SampleInput,observer),offsetof(SampleInput,origin),offsetof(SampleInput,scene_origin),offsetof(SampleInput,world),offsetof(SampleInput,screen),offsetof(SampleInput,projected),offsetof(SampleInput,visible),offsetof(SampleInput,count),offsetof(SampleInput,tolerance),offsetof(SampleInput,gates),offsetof(SampleOutput,samples),offsetof(SampleOutput,polygon),offsetof(SampleOutput,csr)};
    std::memcpy(out,schema,sizeof(schema));return sizeof(schema)/4;
}
extern "C" __declspec(dllexport) void actor_body_samples_probe(unsigned mode,const void* input,void* output,void* image,void* first,void* second,void* const* apis,unsigned csr){
    SampleInput in;SampleOutput o;std::memcpy(&in,input,sizeof(in));std::memcpy(&o,output,sizeof(o));
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);const auto write=[&](std::uint32_t r,const void* p,std::size_t n){std::memcpy(base+r,p,n);};
        write(0x287740,in.base.right.data(),12);write(0x2876e0,in.base.camera.data(),12);write(0x287700,in.base.projection.matrix.data(),64);
        write(0x2876ec,&in.base.projection.x_scale,4);write(0x2876fc,&in.base.projection.y_scale,4);write(0x2e8e68,&in.base.metrics,sizeof(in.base.metrics));
        write(0x287770,in.origin.data(),12);write(0x2a49e0,in.scene_origin.data(),12);write(0x2a49c0,in.gates.data(),3);
        switch(mode){
        case 0:reinterpret_cast<void(*)(const void*,const void*,float,const void*,void*,void*,void*)>(base+0x471cc)(in.base.a.data(),in.base.b.data(),in.base.major,in.observer.data(),o.samples.world.data(),o.samples.screen.data(),o.samples.projected.data());break;
        case 1:reinterpret_cast<void(*)(const void*,const void*,const void*,const void*,void*,void*,void*)>(base+0x4768c)(in.base.a.data(),in.base.b.data(),in.base.right.data(),in.base.translation.data(),o.samples.world.data(),o.samples.screen.data(),o.samples.projected.data());break;
        case 2:reinterpret_cast<void(*)(const void*,const void*,const void*,const void*,int,float,void*)>(base+0x3e220)(in.world.data(),in.screen.data(),in.projected.data(),in.visible.data(),in.count,in.tolerance,&o.polygon);break;
        case 3:reinterpret_cast<void(*)(const void*,const void*,const void*,int,float,const void*,void*)>(base+0x3ec5c)(in.world.data(),in.screen.data(),in.projected.data(),in.count,in.tolerance,in.observer.data(),&o.polygon);break;
        }
    }else{
        neptune::frame_results::Outputs camera{};std::memcpy(camera.position.data(),in.base.camera.data(),12);Q::ProjectionDerived derived{};derived.basis[0]=in.base.right;
        G::Publication publication{};publication.origin=in.scene_origin;publication.enabled=in.gates[0];publication.ready=in.gates[2];
        G::ScenePair scenes{};scenes.scenes={first,second};G::OcclusionApi api{reinterpret_cast<G::Occluded>(apis[0]),reinterpret_cast<G::OccludedPacket>(apis[1]),reinterpret_cast<G::OccludedPacket>(apis[2]),reinterpret_cast<G::OccludedPacket>(apis[3])};
        G::OcclusionContext geometry{publication,in.gates[1],scenes,api};Q::ActorVisibilityContext visibility{in.base.projection,derived,camera,in.base.metrics,in.origin,geometry};
        const Q::ActorBodyProjectionContext c{camera,in.base.projection,in.base.metrics,in.base.right};
        switch(mode){
        case 0:Q::sample_body_capsule(in.base.a,in.base.b,in.base.major,in.observer,o.samples,c);break;
        case 1:Q::sample_body_quad(in.base.a,in.base.b,in.base.right,in.base.translation,o.samples,c);break;
        case 2:Q::split_body_polygon(in.world.data(),in.screen.data(),in.projected.data(),in.visible.data(),in.count,in.tolerance,o.polygon,visibility);break;
        case 3:Q::occlude_body_polygon(in.world.data(),in.screen.data(),in.projected.data(),in.count,in.tolerance,in.observer,o.polygon,visibility);break;
        }
    }
    o.csr=mode<2?_mm_getcsr():csr;_mm_setcsr(old);std::memcpy(output,&o,sizeof(o));
}
