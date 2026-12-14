// EB2 verification only. Original instructions are never application-linked.
#include "trajectory.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace T=neptune::business_read_cycle::trajectory;
namespace G=neptune::business_read_cycle::geometry;
struct Packet {
    T::Parameters parameters;
    std::array<T::Sample,16> samples;
    T::Target target;
    std::array<T::Vector,3> points;
    T::Selection selection;
    float distance;
    std::uint32_t count,skip,flags,null_samples,null_distance,result,mxcsr;
    T::Vector origin;
};
extern "C" __declspec(dllexport) unsigned trajectory_selection_packet_size(){return sizeof(Packet);}
extern "C" __declspec(dllexport) void trajectory_selection_probe(unsigned mode,Packet& p,void* image,
    void* scene0,void* scene1,G::Occluded query,unsigned csr){
    G::Publication publication{};publication.enabled=(p.flags&1)!=0;publication.ready=(p.flags&4)!=0;publication.origin=p.origin;
    const std::uint8_t valid=(p.flags&2)!=0;G::ScenePair scenes{};scenes.scenes={scene0,scene1};
    const G::OcclusionApi api{query,nullptr,nullptr,nullptr};G::OcclusionContext context{publication,valid,scenes,api};
    auto* samples=p.null_samples?nullptr:p.samples.data();float* output=p.null_distance?nullptr:&p.distance;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);
        base[0x2a49c0]=publication.enabled;base[0x2a49c1]=valid;base[0x2a49c2]=publication.ready;
        std::memcpy(base+0x2a49e0,p.origin.data(),12);
        if(mode==0)p.distance=reinterpret_cast<float(*)(const void*,const void*,const void*)>(base+0x4545c)(&p.points[0],&p.points[1],&p.points[2]);
        else if(mode==1)p.result=reinterpret_cast<std::uint8_t(*)(const void*,const void*,float)>(base+0x44c5c)(&p.target,&p.points[0],p.parameters.padding_radius);
        else if(mode==2)p.result=reinterpret_cast<std::uint8_t(*)(const void*,const void*,const void*,std::uint8_t,float*)>(base+0x75684)(&p.parameters,&p.target,&p.points[0],static_cast<std::uint8_t>(p.skip),output);
        else reinterpret_cast<void(*)(const void*,const void*,std::int32_t,void*)>(base+0x75a10)(&p.parameters,samples,static_cast<std::int32_t>(p.count),&p.selection);
    }else{
        if(mode==0)p.distance=T::segment_distance_squared(p.points[0],p.points[1],p.points[2]);
        else if(mode==1)p.result=T::intersects_body(p.target,p.points[0],p.parameters.padding_radius);
        else if(mode==2)p.result=T::accepts(p.parameters,p.target,p.points[0],static_cast<std::uint8_t>(p.skip),output,context);
        else T::select(p.parameters,samples,static_cast<std::int32_t>(p.count),p.selection,context);
    }
    p.mxcsr=_mm_getcsr();_mm_setcsr(old);
}
