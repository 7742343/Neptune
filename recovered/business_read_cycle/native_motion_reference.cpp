// Verification only: original 3ED4 and its original memset on the EB2 CPU.
#include <cstdint>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) unsigned native_motion_reference(void* image,void* state,std::uint64_t identity,std::int64_t timestamp,const void* point,unsigned mxcsr){
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    reinterpret_cast<void(*)(void*,std::uint64_t,std::int64_t,const void*)>(static_cast<unsigned char*>(image)+0x3ed4)(state,identity,timestamp,point);
    const auto flags=_mm_getcsr();_mm_setcsr(previous);return flags;
}
