// Verification only: original CPU adapter and recovered source share real DLLs.
#include "trajectory.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace T=neptune::business_read_cycle::trajectory;
namespace G=neptune::business_read_cycle::geometry;
struct Packet {
    T::Parameters parameters;
    T::Target target;
    float pitch,yaw;
    T::Vector endpoint;
    std::array<T::Sample,384> samples;
    std::int32_t sample_count;
    float time;
    std::array<T::Vector,8> hit_points,hit_normals;
    std::int32_t hit_count;
    std::array<float,8> hit_times;
    std::array<T::Vector,8> first,second;
    std::uint32_t mask,skip,trace_only,flags,result,mxcsr;
    T::Vector origin;
};
extern "C" __declspec(dllexport) unsigned trajectory_simulation_packet_size(){return sizeof(Packet);}
void evaluate(bool quick,Packet& p,void* image,void* scene0,void* scene1,
    G::Intersect intersect,G::GeometryTransform transform,G::Occluded query,unsigned csr){
    G::Publication publication{};publication.enabled=(p.flags&1)!=0;publication.ready=(p.flags&4)!=0;publication.origin=p.origin;
    const std::uint8_t valid=(p.flags&2)!=0;G::ScenePair scenes{};scenes.scenes={scene0,scene1};
    const G::OcclusionApi api{query,nullptr,nullptr,nullptr};G::OcclusionContext occlusion{publication,valid,scenes,api};
    G::HitContext geometry{publication,valid,scenes,intersect,transform};
    T::SimulationOutput output{p.mask&1?&p.endpoint:nullptr,p.mask&2?p.samples.data():nullptr,
        p.mask&4?&p.sample_count:nullptr,p.mask&8?&p.time:nullptr,p.mask&16?p.hit_points.data():nullptr,
        p.mask&32?p.hit_normals.data():nullptr,p.mask&64?&p.hit_count:nullptr,p.mask&128?p.hit_times.data():nullptr,
        p.mask&256?p.first.data():nullptr,p.mask&512?p.second.data():nullptr};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);
        base[0x2a49c0]=publication.enabled;base[0x2a49c1]=valid;base[0x2a49c2]=publication.ready;std::memcpy(base+0x2a49e0,p.origin.data(),12);
        if(quick)p.result=reinterpret_cast<std::uint8_t(*)(const void*,const void*,float,float,std::uint8_t)>(base+0x76aac)
            (&p.parameters,&p.target,p.pitch,p.yaw,static_cast<std::uint8_t>(p.skip));
        else p.result=reinterpret_cast<std::uint8_t(*)(const void*,const void*,float,float,const void*,std::uint8_t,std::uint8_t)>(base+0x75dc8)
            (&p.parameters,&p.target,p.pitch,p.yaw,&output,static_cast<std::uint8_t>(p.skip),static_cast<std::uint8_t>(p.trace_only));
    }else if(quick)p.result=T::reaches(p.parameters,p.target,p.pitch,p.yaw,static_cast<std::uint8_t>(p.skip),geometry,occlusion);
    else p.result=T::simulate(p.parameters,p.target,p.pitch,p.yaw,output,static_cast<std::uint8_t>(p.skip),static_cast<std::uint8_t>(p.trace_only),geometry,occlusion);
    p.mxcsr=_mm_getcsr();_mm_setcsr(old);
}
extern "C" __declspec(dllexport) void trajectory_simulation_probe(Packet& p,void* image,void* scene0,void* scene1,
    G::Intersect intersect,G::GeometryTransform transform,G::Occluded query,unsigned csr){evaluate(false,p,image,scene0,scene1,intersect,transform,query,csr);}
extern "C" __declspec(dllexport) void trajectory_reaches_probe(Packet& p,void* image,void* scene0,void* scene1,
    G::Intersect intersect,G::GeometryTransform transform,G::Occluded query,unsigned csr){evaluate(true,p,image,scene0,scene1,intersect,transform,query,csr);}
