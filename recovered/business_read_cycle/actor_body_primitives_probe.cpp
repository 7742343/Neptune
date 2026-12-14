#include "actor_body_primitives.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
struct Input {
    Q::Actor actor;Q::BodyPolygon polygon;Q::BodyVector a,b,right,translation;
    float major,minor;std::int32_t count;std::array<std::uint32_t,3> colors;
    std::array<float,3> camera;Q::ProjectionState projection;neptune::render_metrics::State metrics;
};
struct Output {
    Q::BodyVector vector;std::array<neptune::draw::Point,6> points;
    std::uint32_t result,size,csr;std::array<std::uint8_t,8192> draw;
};
}
extern "C" __declspec(dllexport) unsigned actor_body_primitives_schema(std::uint32_t* out){
    const std::uint32_t schema[]={sizeof(Input),sizeof(Output),offsetof(Input,actor),offsetof(Input,polygon),offsetof(Input,a),offsetof(Input,b),offsetof(Input,right),offsetof(Input,translation),offsetof(Input,major),offsetof(Input,minor),offsetof(Input,count),offsetof(Input,colors),offsetof(Input,camera),offsetof(Input,projection),offsetof(Input,metrics),offsetof(Output,vector),offsetof(Output,points),offsetof(Output,result),offsetof(Output,size),offsetof(Output,csr),offsetof(Output,draw)};
    std::memcpy(out,schema,sizeof(schema));return sizeof(schema)/4;
}
extern "C" __declspec(dllexport) void actor_body_primitives_probe(unsigned mode,const void* input,void* output,void* image,unsigned csr,unsigned capacity){
    Input in;Output o;std::memcpy(&in,input,sizeof(in));std::memcpy(&o,output,sizeof(o));o.result=0;
    neptune::draw::Writer w{o.draw.data(),o.draw.data()+capacity,nullptr};w.advance=&w.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);const auto write=[&](std::uint32_t r,const void* p,std::size_t n){std::memcpy(base+r,p,n);};
        write(0x287740,in.right.data(),12);write(0x2876e0,in.camera.data(),12);write(0x287700,in.projection.matrix.data(),64);
        write(0x2876ec,&in.projection.x_scale,4);write(0x2876fc,&in.projection.y_scale,4);write(0x2e8e68,&in.metrics,sizeof(in.metrics));
        write(0x2e7f80,&w.cursor,8);write(0x2e7f88,&w.end,8);auto* cursor=base+0x2e7f80;write(0x2e7f90,&cursor,8);
        switch(mode){
        case 0:reinterpret_cast<void(*)(void*,const neptune::draw::Point*,int,unsigned,unsigned)>(base+0x377d8)(nullptr,in.polygon.first.data(),in.count,in.colors[0],in.colors[1]);break;
        case 1:{const void* context[]={nullptr,&in.colors[0],&in.colors[1],&in.colors[2]};reinterpret_cast<void(*)(const void*,const void*)>(base+0x39c8c)(context,&in.polygon);break;}
        case 2:{const neptune::draw::Point a{in.a[0],in.a[1]},b{in.b[0],in.b[1]};reinterpret_cast<void(*)(void*,std::uint64_t,std::uint64_t,float,unsigned)>(base+0x3bc38)(nullptr,std::bit_cast<std::uint64_t>(a),std::bit_cast<std::uint64_t>(b),in.major,in.colors[0]);break;}
        case 3:reinterpret_cast<void*(*)(void*,const void*)>(base+0x44bb8)(o.vector.data(),&in.actor);break;
        case 4:reinterpret_cast<void*(*)(void*,const void*,const void*)>(base+0x43638)(o.vector.data(),&in.actor,in.right.data());break;
        case 5:reinterpret_cast<void*(*)(void*,const void*,const void*)>(base+0x434cc)(o.vector.data(),in.a.data(),in.b.data());break;
        case 6:reinterpret_cast<void*(*)(void*,const void*,const void*,float,float)>(base+0x3e4b4)(o.vector.data(),in.a.data(),in.b.data(),in.major,in.minor);break;
        case 7:o.result=reinterpret_cast<unsigned char(*)(const void*,void*,void*,void*,void*,void*,void*,const void*)>(base+0x3e704)(&in.actor,&o.points[0],&o.points[1],&o.points[2],&o.points[3],&o.points[4],&o.points[5],in.translation.data());break;
        }
        std::memcpy(&w.cursor,base+0x2e7f80,8);
    }else{
        switch(mode){
        case 0:Q::draw_body_polygon(w,in.polygon.first.data(),in.count,in.colors[0],in.colors[1]);break;
        case 1:Q::draw_body_polygons(w,in.polygon,in.colors[0],in.colors[1],in.colors[2]);break;
        case 2:Q::draw_body_capsule(w,{in.a[0],in.a[1]},{in.b[0],in.b[1]},in.major,in.colors[0]);break;
        case 3:o.vector=Q::actor_shoulder_direction(in.actor,in.right);break;
        case 4:o.vector=Q::actor_hip_direction(in.actor,in.right);break;
        case 5:o.vector=Q::normalize_body_axis(in.a,in.b);break;
        case 6:o.vector=Q::body_ellipse_offset(in.a,in.b,in.major,in.minor,in.right);break;
        case 7:{neptune::frame_results::Outputs camera{};std::memcpy(camera.position.data(),in.camera.data(),12);const Q::ActorBodyProjectionContext c{camera,in.projection,in.metrics,in.right};o.result=Q::project_actor_torso(in.actor,o.points,in.translation,c);break;}
        }
    }
    o.csr=_mm_getcsr();_mm_setcsr(old);o.size=static_cast<std::uint32_t>(w.cursor-o.draw.data());std::memcpy(output,&o,sizeof(o));
}
