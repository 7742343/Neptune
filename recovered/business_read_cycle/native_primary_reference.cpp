// Verification-only original CPU boundary calls, never application-linked.
#include <cstdint>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) std::uint32_t native_primary_projection(void* image,unsigned mode,const float* first,const float* second,void* out_first,void* out_second,float scale){
 auto* base=static_cast<std::uint8_t*>(image);const auto old=_mm_getcsr();_mm_setcsr(0x1f80);std::uint32_t result;
 if(mode==0)result=reinterpret_cast<unsigned char(*)(const float*,void*)>(base+0x7e84)(first,out_first);
 else if(mode==1)result=reinterpret_cast<unsigned char(*)(const float*,const float*,void*,void*)>(base+0x8084)(first,second,out_first,out_second);
 else{const auto value=reinterpret_cast<float(*)(const float*,float)>(base+0x42b8)(first,scale);result=_mm_cvtsi128_si32(_mm_castps_si128(_mm_set_ss(value)));}
 _mm_setcsr(old);return result;
}
extern "C" __declspec(dllexport) float native_primary_trig(void* image,unsigned sine,float angle){const auto old=_mm_getcsr();_mm_setcsr(0x1f80);const auto value=reinterpret_cast<float(*)(float)>(static_cast<std::uint8_t*>(image)+(sine?0xf4fe0:0xf4fc0))(angle);_mm_setcsr(old);return value;}
extern "C" __declspec(dllexport) unsigned native_primary_hit(void* image,const float* first,const float* second,float* point,float* normal,float* distance){const auto old=_mm_getcsr();_mm_setcsr(0x1f80);const auto value=reinterpret_cast<unsigned char(*)(const float*,const float*,float*,float*,float*)>(static_cast<std::uint8_t*>(image)+0x294bc)(first,second,point,normal,distance);_mm_setcsr(old);return value;}
extern "C" __declspec(dllexport) void native_primary_basis(void* image,const float* normal,float* first,float* second){reinterpret_cast<void(*)(const float*,float*,float*)>(static_cast<std::uint8_t*>(image)+0x75168)(normal,first,second);}
