// Verification-only original CPU callees; not part of the restored application.
#include <cstdint>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) std::uint32_t native_vehicle_selection_projection(void* image,unsigned mode,const float* point,void* out){
 auto* base=static_cast<std::uint8_t*>(image);const auto old=_mm_getcsr();_mm_setcsr(0x1f80);std::uint32_t result;
 if(mode<2)result=reinterpret_cast<unsigned char(*)(const float*,void*)>(base+(mode?0x7e84:0x7db4))(point,out);
 else result=_mm_cvtsi128_si32(_mm_castps_si128(_mm_set_ss(reinterpret_cast<float(*)(const float*,float)>(base+0x42b8)(point,100.f))));
 _mm_setcsr(old);return result;
}
extern "C" __declspec(dllexport) void native_vehicle_selection_math(void* image,unsigned mode,float* out,const float* first,const float* second){
 auto* base=static_cast<std::uint8_t*>(image);const auto old=_mm_getcsr();_mm_setcsr(0x1f80);
 if(mode==0)reinterpret_cast<void(*)(const float*,float*)>(base+0x3694)(first,out);
 else reinterpret_cast<void*(*)(float*,const float*,const float*)>(base+0x2a48)(out,first,second);
 _mm_setcsr(old);
}
extern "C" __declspec(dllexport) float native_vehicle_selection_atan(void* image,float y,float x){
 const auto old=_mm_getcsr();_mm_setcsr(0x1f80);const auto result=reinterpret_cast<float(*)(float,float)>(static_cast<std::uint8_t*>(image)+0xf4fa0)(y,x);_mm_setcsr(old);return result;
}
