#include "aim_target_points.hpp"
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    Q::Actor actor{};Q::AimPlane plane{};Q::AimVector point{},origin{};std::array<Q::AimVector,20> vertices{};
    std::uint32_t bone{},selected{},result{};std::int32_t count{};std::vector<Field> fields;
    void schema(){
        constexpr std::uint64_t P=0x7e000000000;
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,actor);F(0x1000,plane);F(0x1030,point);F(0x1040,origin);F(0x1050,vertices);F(0x1150,bone);F(0x1154,selected);F(0x1158,result);F(0x115c,count);
#undef F
    }
};
}
extern "C" __declspec(dllexport) unsigned aim_target_points_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned aim_target_points_probe(unsigned mode,std::uint8_t* packet,void* image,unsigned csr){
    Context c;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);
        if(mode==0){reinterpret_cast<void*(*)(void*,Q::AimVector*,const Q::Actor*,std::uint32_t)>(base+0x366c8)(nullptr,&c.point,&c.actor,c.bone);c.result=1;}
        else if(mode==1){reinterpret_cast<void(*)(Q::AimPlane*,const Q::AimVector*,const Q::AimVector*,std::int32_t)>(base+0x3dfb8)(&c.plane,&c.origin,c.vertices.data(),c.count);c.result=1;}
        else if(mode==2)c.result=reinterpret_cast<bool(*)(const Q::Actor*,Q::AimVector*,std::uint32_t*)>(base+0x4272c)(&c.actor,&c.point,&c.selected);
        else c.result=reinterpret_cast<bool(*)(const Q::Actor*,Q::AimVector*)>(base+0x430a0)(&c.actor,&c.point);
    }else{
        if(mode==0){c.point=Q::bone_world_point(c.actor,c.bone);c.result=1;}
        else if(mode==1){Q::construct_ring_plane(c.plane,c.origin,c.vertices.data(),c.count);c.result=1;}
        else if(mode==2)c.result=Q::select_visible_bone(c.actor,c.point,c.selected);
        else c.result=Q::select_visible_ring(c.actor,c.point);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
