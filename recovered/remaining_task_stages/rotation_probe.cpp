#include "rotation_math.hpp"
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) void rotation_math_probe(std::uint32_t mode,const std::uint32_t* input,std::uint32_t* output,std::uint32_t mxcsr){
    float values[4];std::memcpy(values,input,16);const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    if(mode==0){const auto result=neptune::remaining_task_stages::rotation_math::arcsine(values[0]);std::memcpy(output,&result,4);}
    else if(mode==1){const auto result=neptune::remaining_task_stages::rotation_math::arctangent2(values[0],values[1]);std::memcpy(output,&result,4);}
    else if(mode==2){float result[3];neptune::remaining_task_stages::rotation_math::quaternion_to_euler(values,result);std::memcpy(output,result,12);}
    else std::abort();
    _mm_setcsr(previous);
}
