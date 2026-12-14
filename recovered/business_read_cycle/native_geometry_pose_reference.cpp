// EB2-only CPU oracle. Not linked into production recovered code.
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) void native_geometry_pose_reference(const void* image,unsigned mode,const std::uint32_t* input,std::uint32_t* output,unsigned mxcsr){
    const auto* base=static_cast<const unsigned char*>(image);
    alignas(16) float a[16],b[16],out[16];
    std::memcpy(a,input,64);std::memcpy(b,input+16,64);std::memcpy(out,output,64);
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    switch(mode){
    case 0:reinterpret_cast<void(*)(float*,const float*,const float*)>(base+0x32af8)(out,a,b);break;
    case 1:reinterpret_cast<void(*)(float*,const float*,const float*)>(base+0x32bc0)(out,a,b);break;
    case 2:reinterpret_cast<void(*)(const float*,float*,const float*)>(base+0x24b80)(a,out,b);break;
    case 3:reinterpret_cast<void(*)(const float*,float*)>(base+0x281d4)(a,out);break;
    case 4:reinterpret_cast<void(*)(const float*,float*)>(base+0x27ef8)(a,out);break;
    default:std::abort();}
    std::memcpy(output,out,64);_mm_setcsr(previous);
}
