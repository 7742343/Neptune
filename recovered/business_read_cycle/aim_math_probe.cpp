// Verification-only adapter; original machine code executes inside EB2.
#include "aim_math.hpp"
#include <memory>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
extern "C" __attribute__((naked)) void native_aim_atan(void*,const float*,float*){asm volatile("movups (%rdx), %xmm0\n\tsub $40, %rsp\n\tcall *%rcx\n\tadd $40, %rsp\n\tmovups %xmm0, (%r8)\n\tret");}
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    Q::AimVector camera{},point{},delta{},translation{},origin{};std::array<float,16> matrix{};
    std::array<float,4> input{},out{};std::array<neptune::draw::Point,3> segment{};neptune::draw::Point angles{};
    Q::Actor actor{};Q::ActorBodyPolygons polygons{};float radius{},adjustment{},score{},head_scale{},distance{};
    std::uint8_t shrink{},want_score{},result{};std::uint32_t seed{},low{},high{},random{};std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2876e0,camera);F(0x287700,matrix);F(0x5ea9e0,seed);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,point);F(0x10,delta);F(0x20,translation);F(0x30,origin);F(0x40,input);F(0x50,out);F(0x60,segment);F(0x80,angles);
        F(0x90,radius);F(0x94,adjustment);F(0x98,score);F(0x9c,head_scale);F(0xa0,distance);F(0xa4,shrink);F(0xa5,want_score);F(0xa6,result);
        F(0xa8,low);F(0xac,high);F(0xb0,random);F(0x1000,actor);F(0x3000,polygons);
#undef F
    }
};
}
extern "C" __declspec(dllexport) unsigned aim_math_schema(std::uint64_t* out){auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned aim_math_probe(unsigned mode,std::uint8_t* packet,void* image,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    Q::AimCapsuleContext context{c.translation,c.origin,c.matrix,c.shrink,c.adjustment,c.score};
    if(image){auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        if(mode==0)native_aim_atan(base+0xf4fb0,c.input.data(),c.out.data());
        else if(mode==1)reinterpret_cast<void(*)(const float*,const float*,neptune::draw::Point*)>(base+0x4450)(c.point.data(),c.delta.data(),&c.angles);
        else if(mode==2)c.distance=reinterpret_cast<float(*)(neptune::draw::Point,neptune::draw::Point,neptune::draw::Point)>(base+0x45574)(c.segment[0],c.segment[1],c.segment[2]);
        else if(mode==3)reinterpret_cast<void(*)(void*,const float*,const float*,float,const void*)>(base+0x368f8)(&context,c.point.data(),c.delta.data(),c.radius,&c.polygons[0]);
        else if(mode==4)c.result=reinterpret_cast<bool(*)(const float*,const float*,float,const void*,const void*,const float*,float,float*,std::uint8_t)>(base+0x44e08)(c.origin.data(),c.matrix.data(),c.adjustment,&c.actor,&c.polygons,c.translation.data(),c.head_scale,c.want_score?&c.score:nullptr,c.shrink);
        else c.random=reinterpret_cast<std::uint32_t(*)(std::uint32_t,std::uint32_t)>(base+0xb4e14)(c.low,c.high);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        if(mode==0)c.out=Q::aim_arctangent(c.input);
        else if(mode==1)c.angles=Q::angular_displacement(c.point,c.delta,c.camera,c.matrix);
        else if(mode==2)c.distance=Q::segment_distance_squared(c.segment[0],c.segment[1],c.segment[2]);
        else if(mode==3)Q::score_aim_capsule(context,c.point,c.delta,c.radius,c.polygons[0]);
        else if(mode==4)c.result=Q::score_aim_body(c.origin,c.matrix,c.adjustment,c.actor,c.polygons,c.translation,c.head_scale,c.want_score?&c.score:nullptr,c.shrink);
        else c.random=Q::random_between(c.seed,c.low,c.high);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
