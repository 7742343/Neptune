// EB2 original CPU oracle; verification only, never application linked.
#include <bit>
#include <cstdint>
#include <cstring>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) void native_actor_projection_reference(void* image,unsigned mode,void* actor,std::uint32_t* extra,unsigned mxcsr){
    auto* base=static_cast<unsigned char*>(image);const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    float point[3],screen[2],depth;std::memcpy(point,extra,12);std::memcpy(screen,extra+3,8);std::memcpy(&depth,extra+5,4);
    if(mode==0)reinterpret_cast<void(*)(void*,void*)>(base+0x33c58)(nullptr,actor);
    else if(mode==1){extra[7]=reinterpret_cast<unsigned char(*)(const float*,float*,float*)>(base+0x7f7c)(point,screen,&depth);std::memcpy(extra+3,screen,8);std::memcpy(extra+5,&depth,4);}
    else if(mode==2)extra[7]=std::bit_cast<std::uint32_t>(reinterpret_cast<float(*)(const float*,float)>(base+0x42b8)(point,std::bit_cast<float>(extra[6])));
    _mm_setcsr(previous);
}
