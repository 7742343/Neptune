#include "geometry_pose.hpp"
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) void geometry_pose_probe(unsigned mode,const std::uint32_t* input,std::uint32_t* output,unsigned mxcsr){
    alignas(16) float a[16],b[16],out[16];
    std::memcpy(a,input,64);std::memcpy(b,input+16,64);std::memcpy(out,output,64);
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    namespace g=neptune::business_read_cycle::geometry;
    switch(mode){
    case 0:g::rotate_pose_vector(out,a,b);break;
    case 1:g::inverse_rotate_pose_vector(out,a,b);break;
    case 2:g::compose_pose(out,a,b);break;
    case 3:g::inverse_pose(out,a);break;
    case 4:g::pose_matrix(out,a);break;
    default:std::abort();}
    std::memcpy(output,out,64);_mm_setcsr(previous);
}
