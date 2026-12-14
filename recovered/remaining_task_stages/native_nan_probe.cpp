// EB2-only verification fixture, never linked into the recovered application.
// Keep the two original F5928/F592B instructions and operand order intact.
#include "rotation_math.hpp"
#include <cstdint>
#include <cstring>
#include <xmmintrin.h>
#if !defined(__GNUC__) || !defined(__x86_64__)
#error This opcode fixture requires the EB2 MinGW x86-64 toolchain.
#endif

extern "C" __declspec(dllexport) void native_nan_probe(
    const std::uint32_t* input,std::uint32_t* output,std::uint32_t mxcsr){
    float y,x;std::memcpy(&y,input,4);std::memcpy(&x,input+1,4);
    const auto before=_mm_getcsr();
    const __m128 left=_mm_set_ss(y),right=_mm_set_ss(x);__m128 native;
    _mm_setcsr(mxcsr);
    __asm__ volatile(
        "movaps %[left], %%xmm3\n\t"
        "movaps %[right], %%xmm4\n\t"
        "movaps %%xmm3, %%xmm7\n\t"
        "addss %%xmm4, %%xmm7\n\t"
        "movaps %%xmm7, %[out]"
        : [out] "=x" (native)
        : [left] "x" (left),[right] "x" (right)
        : "xmm3","xmm4","xmm7");
    const float a=_mm_cvtss_f32(native);std::memcpy(output,&a,4);
    output[3]=_mm_getcsr();
    _mm_setcsr(mxcsr);
    const float b=_mm_cvtss_f32(_mm_add_ss(left,right));std::memcpy(output+1,&b,4);
    output[4]=_mm_getcsr();
    _mm_setcsr(mxcsr);
    const float c=neptune::remaining_task_stages::rotation_math::arctangent2(y,x);
    std::memcpy(output+2,&c,4);output[5]=_mm_getcsr();
    _mm_setcsr(before);
}
