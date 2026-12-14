// Verification adapter only; production has no mapped-image dependency.
#include "actor_visibility.hpp"
#include <bit>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace G=Q::geometry;
namespace {template<class T>T get(const std::uint8_t* p,std::size_t off){T v;std::memcpy(&v,p+off,sizeof(v));return v;}}
extern "C" __declspec(dllexport) void actor_visibility_probe(unsigned mode,std::uint8_t* data,void* first,void* second,void* const* apis,unsigned csr){
    Q::Actor actor;std::memcpy(&actor,data,sizeof(actor));
    Q::ProjectionState projection{get<float>(data,0x900),get<float>(data,0x904),get<std::array<float,16>>(data,0x910)};
    Q::ProjectionDerived derived{};derived.basis[0]=get<std::array<float,3>>(data,0x8d0);derived.basis[1]=get<std::array<float,3>>(data,0x8e0);
    neptune::frame_results::Outputs camera{};std::memcpy(camera.position.data(),data+0x8f0,12);
    const auto metrics=get<neptune::render_metrics::State>(data,0x950);const auto origin=get<std::array<float,3>>(data,0x8b0);
    G::Publication publication{};publication.origin=get<std::array<float,3>>(data,0x8c0);publication.enabled=data[0x8cc];publication.ready=data[0x8ce];
    G::ScenePair scenes{};scenes.scenes={first,second};
    G::OcclusionApi api{reinterpret_cast<G::Occluded>(apis[0]),reinterpret_cast<G::OccludedPacket>(apis[1]),reinterpret_cast<G::OccludedPacket>(apis[2]),reinterpret_cast<G::OccludedPacket>(apis[3])};
    G::OcclusionContext geometry{publication,data[0x8cd],scenes,api};Q::ActorVisibilityContext context{projection,derived,camera,metrics,origin,geometry};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(mode==0)Q::project_actor_joints(actor,context);
    else if(mode==1)Q::sample_actor_ring(actor,context);
    else if(mode==2)Q::update_actor_visibility(actor,context);
    else if(mode==3){auto a=get<std::array<float,3>>(data,0x990),b=get<std::array<float,3>>(data,0x9a0),out=get<std::array<float,3>>(data,0x9b0);Q::actor_visibility_boundary(out.data(),a.data(),b.data(),data[0x9c4],get<float>(data,0x9c0),context);std::memcpy(data+0x9b0,out.data(),12);}
    else if(mode==4){Q::project_actor_joints(actor,context);Q::sample_actor_ring(actor,context);Q::update_actor_visibility(actor,context);}
    else {const auto value=Q::visibility_arccosine(get<float>(data,0x9c8));std::memcpy(data+0x9cc,&value,4);}
    _mm_setcsr(old);std::memcpy(data,&actor,sizeof(actor));
}
