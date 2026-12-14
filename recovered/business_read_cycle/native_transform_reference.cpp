// EB2 CPU-only verification. Not linked into recovered application code.
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) void native_transform_reference(const void* image,unsigned mode,const std::uint32_t* input,std::uint32_t* output,unsigned mxcsr){
    const auto base=static_cast<const unsigned char*>(image);
    alignas(16) float a[16],b[16],c[16],out[16];
    std::memcpy(a,input,64);std::memcpy(b,input+16,64);std::memcpy(c,input+32,64);std::memcpy(out,output,64);
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    using Three=void(*)(float*,const float*,const float*);
    using Two=void(*)(float*,const float*);
    using Normalize=void(*)(float*,float);
    switch(mode){
    case 0:reinterpret_cast<Three>(base+0x25ec)(out,a,b);break;
    case 1:reinterpret_cast<Three>(base+0x2a60)(out,a,b);break;
    case 2:reinterpret_cast<Two>(base+0x32bc)(out,a);break;
    case 3:std::memcpy(out,a,64);reinterpret_cast<Normalize>(base+0x384c)(out,c[0]);break;
    case 4:std::memcpy(out,a,16);reinterpret_cast<Normalize>(base+0x40a4)(out,c[0]);break;
    case 5:reinterpret_cast<Three>(base+0x3a6c)(out,a,b);break;
    case 6:reinterpret_cast<void(*)(const float*,float*)>(base+0x3b58)(a,out);break;
    case 7:reinterpret_cast<void(*)(const float*,const float*,const float*,float*)>(base+0x3004)(a,b,c,out);break;
    case 8:reinterpret_cast<Three>(base+0x3600)(out,a,b);break;
    case 9:reinterpret_cast<Three>(base+0x34d8)(out,a,b);break;
    default:std::abort();}
    std::memcpy(output,out,64);_mm_setcsr(previous);
}
