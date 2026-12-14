// Audited original CPU routines for EB2 verification only. Not application code.
#include <bit>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) void native_projection_reference(void* image,unsigned mode,const std::uint32_t* in,std::uint32_t* out,unsigned mxcsr){
    auto* base=static_cast<unsigned char*>(image);
    const auto write=[&](std::uint32_t offset,const void* source,std::size_t count){std::memcpy(base+offset,source,count);};
    const auto read=[&](std::uint32_t offset,void* destination,std::size_t count){std::memcpy(destination,base+offset,count);};
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    switch(mode){
    case 0:out[0]=std::bit_cast<std::uint32_t>(reinterpret_cast<float(*)(float)>(base+0xf5050)(std::bit_cast<float>(in[0])));break;
    case 1:{float rotation[3],matrix[16];std::memcpy(rotation,in,12);reinterpret_cast<void(*)(const float*,float*)>(base+0x7b20)(rotation,matrix);std::memcpy(out,matrix,64);break;}
    case 2:
        write(0x2876f0,in,12);write(0x209020,in+3,4);write(0x2e8e70,in+4,4);write(0x2e86b8,in+5,4);write(0x2876cc,in+6,4);write(0x28769e,in+7,1);write(0x28774c,in+8,4);
        reinterpret_cast<void(*)()>(base+0x319c)();
        read(0x287700,out,64);read(0x2876ec,out+16,4);read(0x2876fc,out+17,4);read(0x2876cc,out+18,4);out[19]=base[0x28769e];
        read(0x287740,out+20,12);read(0x287750,out+23,12);read(0x287760,out+26,12);read(0x28774c,out+29,4);break;
    case 3:
        write(0x209008,in,8);write(0x209020,in+2,4);write(0x2876d0,in+3,8);reinterpret_cast<void(*)()>(base+0x3e78)();read(0x2876a8,out,8);break;
    default:std::abort();
    }
    _mm_setcsr(previous);
}
