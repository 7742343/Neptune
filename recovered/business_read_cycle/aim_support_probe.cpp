// Test-only original CPU and real Embree adapter. Not used by the application.
#include "aim_support.hpp"
#include <bit>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace G=Q::geometry;
namespace {
struct Input {
    Q::AimVector from,to;std::array<float,4> quaternion;
    float first,second,lower,upper;
    std::int32_t count;std::uint32_t color,callback;
    Q::AimVector camera;Q::ProjectionState projection;Q::ProjectionDerived derived;neptune::render_metrics::State metrics;
    Q::AimVector geometry_origin;std::array<std::uint8_t,3> gates;
    std::array<std::array<float,4>,32> samples;
};
struct Output {
    float yaw,value;neptune::draw::Point point;std::uint32_t result,count;
    std::array<neptune::draw::Point,2> candidates;
    std::uint32_t size,csr;std::array<std::uint8_t,8192> draw;
};
thread_local Output* active;
void native_candidate(float angle,float time){active->candidates[active->count++]={angle,time};}
void recovered_candidate(void*,float angle,float time){native_candidate(angle,time);}
}
extern "C" __declspec(dllexport) unsigned aim_support_schema(std::uint32_t* out){
    const std::uint32_t fields[]={sizeof(Input),sizeof(Output),offsetof(Input,from),offsetof(Input,to),offsetof(Input,quaternion),offsetof(Input,first),offsetof(Input,second),offsetof(Input,lower),offsetof(Input,upper),offsetof(Input,count),offsetof(Input,color),offsetof(Input,callback),offsetof(Input,camera),offsetof(Input,projection),offsetof(Input,derived),offsetof(Input,metrics),offsetof(Input,geometry_origin),offsetof(Input,gates),offsetof(Input,samples),offsetof(Output,yaw),offsetof(Output,value),offsetof(Output,point),offsetof(Output,result),offsetof(Output,count),offsetof(Output,candidates),offsetof(Output,size),offsetof(Output,csr),offsetof(Output,draw)};
    std::memcpy(out,fields,sizeof(fields));return sizeof(fields)/4;
}
extern "C" __declspec(dllexport) void aim_support_probe(unsigned mode,const void* input,void* output,void* image,void* first,void* second,void* const* functions,unsigned csr,unsigned capacity){
    Input in;Output out;std::memcpy(&in,input,sizeof(in));std::memcpy(&out,output,sizeof(out));out.count=0;out.result=0;
    active=&out;neptune::draw::Writer writer{out.draw.data(),out.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    neptune::frame_results::Outputs camera{};std::memcpy(camera.position.data(),in.camera.data(),12);Q::AimProjectionContext context{camera,in.projection,in.derived,in.metrics};
    G::Publication publication{};publication.origin=in.geometry_origin;publication.enabled=in.gates[0];publication.ready=in.gates[2];G::ScenePair scenes{};scenes.scenes={first,second};
    const G::OcclusionApi api{reinterpret_cast<G::Occluded>(functions[0]),reinterpret_cast<G::OccludedPacket>(functions[1]),reinterpret_cast<G::OccludedPacket>(functions[2]),reinterpret_cast<G::OccludedPacket>(functions[3])};
    G::OcclusionContext geometry{publication,in.gates[1],scenes,api};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);const auto put=[&](unsigned r,const void* p,unsigned n){std::memcpy(base+r,p,n);};
        put(0x2a66fc,in.quaternion.data(),16);put(0x2876e0,in.camera.data(),12);put(0x287760,in.derived.basis[2].data(),12);
        put(0x2876ec,&in.projection.x_scale,4);put(0x2876fc,&in.projection.y_scale,4);put(0x287700,in.projection.matrix.data(),64);put(0x2e8e68,&in.metrics,sizeof(in.metrics));
        put(0x2a49e0,in.geometry_origin.data(),12);put(0x2a49c0,in.gates.data(),3);put(0x2e7f80,&writer.cursor,8);put(0x2e7f88,&writer.end,8);auto* cursor=base+0x2e7f80;put(0x2e7f90,&cursor,8);
        switch(mode){
        case 0:out.result=reinterpret_cast<std::uint8_t(*)(void*,const float*,const float*,float)>(base+0x38dd8)(nullptr,in.from.data(),in.to.data(),in.first);break;
        case 1:out.result=reinterpret_cast<std::uint8_t(*)(const float*,const float*,float,float,float*,void(*)(float,float))>(base+0x2b6c)(in.from.data(),in.to.data(),in.first,in.second,&out.yaw,in.callback?native_candidate:nullptr);break;
        case 2:out.value=reinterpret_cast<float(*)(float,float)>(base+0x4200)(in.first,in.second);break;
        case 3:reinterpret_cast<void(*)(void*,const void*,int,float,float,unsigned,float)>(base+0x39d24)(nullptr,in.samples.data(),in.count,in.lower,in.upper,in.color,in.first);break;
        case 4:out.result=reinterpret_cast<std::uint8_t(*)(void*,float,float,void*)>(base+0x39e38)(nullptr,in.first,in.second,&out.point);break;
        case 5:out.result=reinterpret_cast<std::uint8_t(*)(const void*,void*)>(base+0x7cbc)(in.to.data(),&out.point);break;
        }
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        switch(mode){
        case 0:out.result=Q::cone_clear(in.from,in.to,in.first,in.quaternion,geometry);break;
        case 1:out.result=Q::launch_candidates(in.from,in.to,in.first,in.second,out.yaw,{nullptr,in.callback?recovered_candidate:nullptr});break;
        case 2:out.value=Q::radius_angle(in.first,in.second,context);break;
        case 3:Q::draw_aim_trajectory(in.samples[0].data(),in.count,in.lower,in.upper,in.color,in.first,writer,context);break;
        case 4:out.result=Q::project_launch_marker(in.first,in.second,out.point,context);break;
        case 5:out.result=Q::project_in_viewport(in.to.data(),out.point,context);break;
        }
    }
    out.csr=_mm_getcsr();_mm_setcsr(old);active=nullptr;out.size=static_cast<std::uint32_t>(writer.cursor-out.draw.data());std::memcpy(output,&out,sizeof(out));
}
