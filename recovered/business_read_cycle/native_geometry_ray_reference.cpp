// Verification-only original CPU oracle. Never application-linked.
#include <cstdint>
#include <cstring>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) void native_geometry_ray_reference(void* image,unsigned mode,std::uint8_t* packet,unsigned mxcsr){
    auto* base=static_cast<std::uint8_t*>(image);float start[3],end[3];alignas(16) std::uint32_t ray[24],indices[1024];std::uint32_t count,result,choice;
    std::memcpy(start,packet,12);std::memcpy(end,packet+12,12);std::memcpy(ray,packet+48,96);std::memcpy(indices,packet+144,4096);
    std::memcpy(&count,packet+4240,4);std::memcpy(&result,packet+4244,4);std::memcpy(&choice,packet+4248,4);std::memcpy(base+0x2a49e0,packet+24,12);
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    if(mode==0)result=reinterpret_cast<unsigned char(*)(const float*,const float*,void*)>(base+0x30fdc)(start,end,ray);
    else if(mode==1)reinterpret_cast<void(*)(const float*,const float*,void*,unsigned char)>(base+0x257c4)(start,end,ray,choice!=0);
    else result=reinterpret_cast<std::uint32_t(*)(const std::uint32_t*,std::uint32_t)>(base+0x23570)(indices,count);
    _mm_setcsr(previous);std::memcpy(packet+48,ray,96);std::memcpy(packet+4244,&result,4);
}
