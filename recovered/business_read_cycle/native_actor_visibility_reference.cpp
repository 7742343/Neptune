// Verification-only original CPU oracle and real Embree call counters.
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <xmmintrin.h>
namespace {
using One=void(*)(void*,void*,void*);
using Packet=void(*)(const std::int32_t*,void*,void*,void*);
std::array<void*,4> engines{};
std::array<std::uint64_t,8> counters{};
void one(void* scene,void* ray,void* args){++counters[0];reinterpret_cast<One>(engines[0])(scene,ray,args);if(static_cast<float*>(ray)[8]<0)++counters[4];}
template<unsigned N,unsigned I>void packet(const std::int32_t* valid,void* scene,void* ray,void* args){
    ++counters[I];reinterpret_cast<Packet>(engines[I])(valid,scene,ray,args);
    for(unsigned j=0;j<N;++j)if(valid[j]==-1&&static_cast<float*>(ray)[8*N+j]<0)++counters[4+I];
}
}
extern "C" __declspec(dllexport) void actor_visibility_engine_bind(void** functions){
    for(unsigned i=0;i<4;++i)engines[i]=functions[i];
    functions[0]=reinterpret_cast<void*>(&one);functions[1]=reinterpret_cast<void*>(&packet<4,1>);functions[2]=reinterpret_cast<void*>(&packet<8,2>);functions[3]=reinterpret_cast<void*>(&packet<16,3>);
}
extern "C" __declspec(dllexport) void actor_visibility_engine_stats(std::uint64_t* out){std::memcpy(out,counters.data(),sizeof(counters));counters.fill(0);}
extern "C" __declspec(dllexport) void native_actor_visibility_reference(void* image,unsigned mode,std::uint8_t* data,unsigned csr){
    auto* base=static_cast<std::uint8_t*>(image);
    const std::array<std::array<unsigned,3>,10> fields{{{0x287770,0x8b0,12},{0x2a49e0,0x8c0,12},{0x2a49c0,0x8cc,3},{0x287740,0x8d0,12},{0x287750,0x8e0,12},{0x2876e0,0x8f0,12},{0x2876ec,0x900,4},{0x2876fc,0x904,4},{0x287700,0x910,64},{0x2e8e68,0x950,56}}};
    for(const auto& field:fields)std::memcpy(base+field[0],data+field[1],field[2]);
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(mode<3){const unsigned rvas[]{0x42244,0x436d4,0x43938};reinterpret_cast<void(*)(void*)>(base+rvas[mode])(data);}
    else if(mode==3){float tolerance;std::memcpy(&tolerance,data+0x9c0,4);reinterpret_cast<float*(*)(void*,const void*,const void*,std::uint8_t,float)>(base+0x4489c)(data+0x9b0,data+0x990,data+0x9a0,data[0x9c4],tolerance);}
    else if(mode==4)for(auto rva:{0x42244,0x436d4,0x43938})reinterpret_cast<void(*)(void*)>(base+rva)(data);
    else{float input;std::memcpy(&input,data+0x9c8,4);const auto value=reinterpret_cast<float(*)(float)>(base+0xf5400)(input);std::memcpy(data+0x9cc,&value,4);}
    _mm_setcsr(old);
}
