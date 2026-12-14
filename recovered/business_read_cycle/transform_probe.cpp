#include "transform_math.hpp"
#include <bit>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) void transform_math_probe(unsigned mode,const std::uint32_t* input,std::uint32_t* output,unsigned mxcsr){
    alignas(16) float a[16],b[16],c[16],out[16];
    std::memcpy(a,input,64);std::memcpy(b,input+16,64);std::memcpy(c,input+32,64);std::memcpy(out,output,64);
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    namespace t=neptune::business_read_cycle::transform_math;
    switch(mode){
    case 0:t::matrix_multiply(out,a,b);break;
    case 1:t::quaternion_multiply(out,a,b);break;
    case 2:t::matrix_to_quaternion(out,a);break;
    case 3:std::memcpy(out,a,64);t::normalize_axes(out,c[0]);break;
    case 4:std::memcpy(out,a,16);t::normalize_quaternion(out,c[0]);break;
    case 5:t::rotate_vector(out,a,b);break;
    case 6:t::euler_quaternion(a,out);break;
    case 7:t::matrix_compose(a,b,c,out);break;
    case 8:t::compose_negative(out,a,b);break;
    case 9:t::compose(out,a,b);break;
    default:std::abort();}
    std::memcpy(output,out,64);_mm_setcsr(previous);
}
