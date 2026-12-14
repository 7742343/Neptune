// Verification-only real CPU execution of original captured instructions.
#include <cstdint>
#include <cstring>
#include <xmmintrin.h>
namespace {
std::uint32_t stack_pattern=0;
volatile std::uint32_t stack_sink;
__declspec(noinline) void seed_stack(){volatile std::uint32_t words[2048];for(unsigned i=0;i<2048;++i)words[i]=stack_pattern;stack_sink=words[0];}
}
extern "C" __declspec(dllexport) void native_geometry_occlusion_stack_pattern(std::uint32_t value){stack_pattern=value;}
extern "C" __declspec(dllexport) void native_geometry_occlusion_reference(void* image,std::uint32_t mode,std::uint8_t* data,unsigned csr){
    auto* base=static_cast<std::uint8_t*>(image);float from[3],points[384];
    alignas(64) std::int32_t valid[16];alignas(64) std::uint32_t rays[384];std::uint32_t choice;std::uint64_t result;
    std::memcpy(from,data,12);std::memcpy(points,data+16,1536);std::memcpy(base+0x2a49e0,data+1552,12);
    std::memcpy(base+0x2a49c0,data+1564,3);std::memcpy(&choice,data+1568,4);
    std::memcpy(valid,data+1600,64);std::memcpy(rays,data+1664,1536);std::memcpy(&result,data+3200,8);
    const auto old=_mm_getcsr();if(mode==4)seed_stack();_mm_setcsr(csr);
    if(mode==0)reinterpret_cast<void(*)(const float*,const float*,void*,unsigned char)>(base+0x256cc)(from,points,rays,choice!=0);
    else if(mode<4){const unsigned rvas[]{0,0x258a8,0x258e0,0x25694};reinterpret_cast<void(*)(const float*,const float*,void*,void*,unsigned char)>(base+rvas[mode])(from,points,valid,rays,choice!=0);}
    else result=reinterpret_cast<std::uint64_t(*)(const float*,const float*,std::int8_t)>(base+0x291c4)(from,points,static_cast<std::int8_t>(data[1567]));
    const auto after=_mm_getcsr();_mm_setcsr(old);
    std::memcpy(data+1600,valid,64);std::memcpy(data+1664,rays,1536);std::memcpy(data+3200,&result,8);std::memcpy(data+3208,&after,4);
}
