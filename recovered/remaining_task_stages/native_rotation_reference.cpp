// Verification-only EB2 CPU bridge. Never linked to the recovered application.
// The caller maps the original image as read-only data, enabling only the
// three audited math code pages; no original startup or imports are invoked.
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <xmmintrin.h>

extern "C" __declspec(dllexport) void native_rotation_reference(
    const void* image,std::uint32_t mode,const std::uint32_t* input,
    std::uint32_t* output,std::uint32_t mxcsr){
    const auto base=static_cast<const unsigned char*>(image);
    alignas(16) float values[4];std::memcpy(values,input,16);
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    if(mode==0){
        const auto fn=reinterpret_cast<float(*)(float)>(base+0xf4f90);
        const float result=fn(values[0]);std::memcpy(output,&result,4);
    }else if(mode==1){
        const auto fn=reinterpret_cast<float(*)(float,float)>(base+0xf4fa0);
        const float result=fn(values[0],values[1]);std::memcpy(output,&result,4);
    }else if(mode==2){
        const auto fn=reinterpret_cast<void(*)(const float*,float*)>(base+0x3694);
        alignas(16) float result[4]={};fn(values,result);std::memcpy(output,result,12);
    }else std::abort();
    _mm_setcsr(previous);
}
