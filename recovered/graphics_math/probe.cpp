#include "trig.hpp"
#include <cstdint>
#include <cstring>
extern "C" __declspec(dllexport) std::uint32_t trig_probe(std::uint32_t mode,std::uint32_t input){
    float x;std::memcpy(&x,&input,4);const float result=mode?neptune::graphics_math::sine(x):neptune::graphics_math::cosine(x);
    std::uint32_t bits;std::memcpy(&bits,&result,4);return bits;
}
