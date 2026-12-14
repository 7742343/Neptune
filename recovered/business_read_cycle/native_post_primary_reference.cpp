// Verification-only original CPU oracle; never application-linked.
#include <cstdint>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) std::uint32_t native_post_primary_reference(void* image,const float* point,void* output){
 const auto old=_mm_getcsr();_mm_setcsr(0x1f80);const auto result=reinterpret_cast<unsigned char(*)(const float*,void*)>(static_cast<std::uint8_t*>(image)+0x7db4)(point,output);_mm_setcsr(old);return result;
}
