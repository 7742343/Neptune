#include "actor_body_samples_probe.cpp"
#include "actor_skeleton.hpp"
namespace {
struct SkeletonInput {SampleInput base;neptune::config::Storage options;std::array<std::uint32_t,4> colors;float stroke;std::uint8_t occlusion;};
struct SkeletonOutput {Q::Actor actor;std::uint32_t size;std::array<std::uint8_t,65536> draw;};
}
extern "C" __declspec(dllexport) unsigned actor_skeleton_schema(std::uint32_t* out){
    const std::uint32_t schema[]={sizeof(SkeletonInput),sizeof(SkeletonOutput),offsetof(SkeletonInput,options),offsetof(SkeletonInput,colors),offsetof(SkeletonInput,stroke),offsetof(SkeletonInput,occlusion),offsetof(SkeletonOutput,actor),offsetof(SkeletonOutput,size),offsetof(SkeletonOutput,draw)};
    std::memcpy(out,schema,sizeof(schema));return sizeof(schema)/4;
}
extern "C" __declspec(dllexport) void actor_skeleton_probe(const void* input,void* output,void* image,void* first,void* second,void* const* apis,unsigned csr,unsigned capacity){
    SkeletonInput in;SkeletonOutput o;std::memcpy(&in,input,sizeof(in));std::memcpy(&o,output,sizeof(o));auto& b=in.base;o.actor=b.base.actor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);neptune::draw::Writer writer{o.draw.data(),o.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);const auto write=[&](std::uint32_t r,const void* p,std::size_t n){std::memcpy(base+r,p,n);};
        write(0x287740,b.base.right.data(),12);write(0x2876e0,b.base.camera.data(),12);write(0x287700,b.base.projection.matrix.data(),64);
        write(0x2876ec,&b.base.projection.x_scale,4);write(0x2876fc,&b.base.projection.y_scale,4);write(0x2e8e68,&b.base.metrics,sizeof(b.base.metrics));
        write(0x287770,b.origin.data(),12);write(0x2a49e0,b.scene_origin.data(),12);write(0x2a49c0,b.gates.data(),3);
        write(0x2a60e0,in.options.values.data(),in.options.values.size());
        write(0x2e7f80,&writer.cursor,8);write(0x2e7f88,&writer.end,8);auto* cursor=base+0x2e7f80;write(0x2e7f90,&cursor,8);
        reinterpret_cast<void(*)(void*,unsigned char,unsigned,unsigned,unsigned,unsigned,float)>(base+0x40794)(&o.actor,in.occlusion,in.colors[0],in.colors[1],in.colors[2],in.colors[3],in.stroke);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        neptune::frame_results::Outputs camera{};std::memcpy(camera.position.data(),b.base.camera.data(),12);Q::ProjectionDerived derived{};derived.basis[0]=b.base.right;
        G::Publication publication{};publication.origin=b.scene_origin;publication.enabled=b.gates[0];publication.ready=b.gates[2];
        G::ScenePair scenes{};scenes.scenes={first,second};G::OcclusionApi api{reinterpret_cast<G::Occluded>(apis[0]),reinterpret_cast<G::OccludedPacket>(apis[1]),reinterpret_cast<G::OccludedPacket>(apis[2]),reinterpret_cast<G::OccludedPacket>(apis[3])};
        G::OcclusionContext geometry{publication,b.gates[1],scenes,api};Q::ActorVisibilityContext visibility{b.base.projection,derived,camera,b.base.metrics,b.origin,geometry};
        Q::ActorSkeletonContext context{in.options,visibility,writer};
        Q::draw_actor_skeleton(o.actor,in.occlusion!=0,in.colors[0],in.colors[1],in.colors[2],in.colors[3],in.stroke,context);
    }
    _mm_setcsr(old);o.size=static_cast<std::uint32_t>(writer.cursor-o.draw.data());std::memcpy(output,&o,sizeof(o));
}
