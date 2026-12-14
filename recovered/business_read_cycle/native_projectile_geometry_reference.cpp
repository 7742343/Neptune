// Verification-only original CPU oracle; never application-linked.
#include "projectile_geometry_probe.hpp"
#include <cstring>
#include <xmmintrin.h>
using namespace neptune::business_read_cycle;
extern "C" __declspec(dllexport) void native_projectile_geometry_reference(void* image,unsigned mode,ProjectileGeometryPacket& p,unsigned mxcsr){
    auto* base=static_cast<std::uint8_t*>(image);
    std::memcpy(base+0x2a49e0,p.origin.data(),12);base[0x2a49c0]=p.flags&1;base[0x2a49c1]=p.flags&2;base[0x2a49c2]=p.flags&4;
    std::memcpy(base+0x2876e0,p.camera.data(),12);std::memcpy(base+0x2876ec,&p.projection.x_scale,4);std::memcpy(base+0x2876fc,&p.projection.y_scale,4);
    std::memcpy(base+0x287700,p.projection.matrix.data(),64);std::memcpy(base+0x2e8e68,&p.metrics,56);
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    if(mode==0)reinterpret_cast<void(*)(float*,float*,float*)>(base+0x75168)(p.first.data(),p.hit.data(),p.normal.data());
    else if(mode==1)p.result=reinterpret_cast<unsigned char(*)(float*,float*,void*,void*)>(base+0x8084)(p.first.data(),p.second.data(),&p.screen[0],&p.screen[1]);
    else p.result=reinterpret_cast<unsigned char(*)(float*,float*,float*,float*,float*)>(base+0x294bc)(p.first.data(),p.second.data(),p.options&1?p.hit.data():nullptr,p.options&2?p.normal.data():nullptr,p.options&4?&p.distance:nullptr);
    p.mxcsr=_mm_getcsr();_mm_setcsr(previous);
}
