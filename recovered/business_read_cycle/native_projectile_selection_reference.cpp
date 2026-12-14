// Verification-only original CPU callees for composed 59A43..59C76.
#include <cstdint>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) std::uint32_t native_projectile_selection_projection(void* image,unsigned mode,const float* point,void* out){
 const auto old=_mm_getcsr();_mm_setcsr(0x1f80);auto* base=static_cast<std::uint8_t*>(image);std::uint32_t result;
 if(mode==0)result=reinterpret_cast<unsigned char(*)(const float*,void*)>(base+0x7e84)(point,out);
 else result=_mm_cvtsi128_si32(_mm_castps_si128(_mm_set_ss(reinterpret_cast<float(*)(const float*,float)>(base+0x42b8)(point,100.f))));
 _mm_setcsr(old);return result;
}
extern "C" __declspec(dllexport) std::uint64_t native_projectile_selection_occlusion(void* image,const float* from,const float* to){
 const auto old=_mm_getcsr();_mm_setcsr(0x1f80);const auto result=reinterpret_cast<std::uint64_t(*)(const float*,const float*,std::int8_t)>(static_cast<std::uint8_t*>(image)+0x291c4)(from,to,1);_mm_setcsr(old);return result;
}
