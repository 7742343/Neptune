// Test-only native original entry. Never linked into production.
#include "trajectory_draw.hpp"
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace T=Q::trajectory;
namespace {
struct Input {
    std::array<T::Vector,8> points,first,second;
    std::array<float,8> times;
    std::int32_t count;std::uint32_t null_times,latest,color;
    float start,end,thickness,radius;
    T::Vector camera;Q::ProjectionState projection;Q::ProjectionDerived derived;neptune::render_metrics::State metrics;
};
struct Output{std::uint32_t size,csr;std::array<std::uint8_t,16384> draw;};
}
extern "C" __declspec(dllexport) unsigned trajectory_draw_schema(std::uint32_t* out){
    const std::uint32_t fields[]={sizeof(Input),sizeof(Output),offsetof(Input,points),offsetof(Input,first),offsetof(Input,second),offsetof(Input,times),offsetof(Input,count),offsetof(Input,null_times),offsetof(Input,latest),offsetof(Input,color),offsetof(Input,start),offsetof(Input,end),offsetof(Input,thickness),offsetof(Input,radius),offsetof(Input,camera),offsetof(Input,projection),offsetof(Input,derived),offsetof(Input,metrics),offsetof(Output,size),offsetof(Output,csr),offsetof(Output,draw)};
    std::memcpy(out,fields,sizeof(fields));return sizeof(fields)/4;
}
extern "C" __declspec(dllexport) void trajectory_draw_probe(const void* input,void* output,void* image,unsigned csr,unsigned capacity){
    Input in;Output out;std::memcpy(&in,input,sizeof(in));std::memcpy(&out,output,sizeof(out));
    neptune::draw::Writer writer{out.draw.data(),out.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    neptune::frame_results::Outputs camera{};std::memcpy(camera.position.data(),in.camera.data(),12);
    const Q::AimProjectionContext context{camera,in.projection,in.derived,in.metrics};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);const auto put=[&](unsigned r,const void* p,unsigned n){std::memcpy(base+r,p,n);};
        put(0x2876e0,in.camera.data(),12);put(0x2876ec,&in.projection.x_scale,4);put(0x2876fc,&in.projection.y_scale,4);put(0x287700,in.projection.matrix.data(),64);put(0x2e8e68,&in.metrics,sizeof(in.metrics));
        put(0x2e7f80,&writer.cursor,8);put(0x2e7f88,&writer.end,8);auto* cursor=base+0x2e7f80;put(0x2e7f90,&cursor,8);
        using Entry=void(*)(const void*,const void*,const void*,std::int32_t,const float*,float,float,std::uint32_t,float,float,std::uint8_t);
        reinterpret_cast<Entry>(base+0x75270)(in.points.data(),in.first.data(),in.second.data(),in.count,in.null_times?nullptr:in.times.data(),in.start,in.end,in.color,in.thickness,in.radius,static_cast<std::uint8_t>(in.latest));
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else T::draw_hits(in.points.data(),in.first.data(),in.second.data(),in.count,in.null_times?nullptr:in.times.data(),in.start,in.end,in.color,in.thickness,in.radius,static_cast<std::uint8_t>(in.latest),writer,context);
    out.csr=_mm_getcsr();_mm_setcsr(old);out.size=static_cast<std::uint32_t>(writer.cursor-out.draw.data());std::memcpy(output,&out,sizeof(out));
}
