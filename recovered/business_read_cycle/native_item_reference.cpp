// Verification only; no original-image execution is linked into production.
#include <cstdint>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) unsigned native_item_projection(void* image,const float* point,float* output){
    const auto previous=_mm_getcsr();_mm_setcsr(0x1f80);const auto result=reinterpret_cast<unsigned char(*)(const float*,float*)>(static_cast<unsigned char*>(image)+0x7e84)(point,output);_mm_setcsr(previous);return result;
}
