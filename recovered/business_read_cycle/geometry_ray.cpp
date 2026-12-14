#include "geometry_ray.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle::geometry {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
}
bool prepare_ray(const float* start,const float* end,RayHit& ray,const std::array<float,3>& origin){
    std::array<float,3> from,to;std::memcpy(from.data(),start,12);std::memcpy(to.data(),end,12);
    const float dx=sub(to[0],from[0]),dy=sub(to[1],from[1]),dz=sub(to[2],from[2]);
    ray.words[4]=std::bit_cast<std::uint32_t>(dx);ray.words[5]=std::bit_cast<std::uint32_t>(dy);ray.words[6]=std::bit_cast<std::uint32_t>(dz);
    const auto length2=add(add(mul(dy,dy),mul(dx,dx)),mul(dz,dz));
    if(length2<std::bit_cast<float>(0x2b8cbcccu))return false;
    ray.words[0]=std::bit_cast<std::uint32_t>(add(from[0],origin[0]));ray.words[1]=std::bit_cast<std::uint32_t>(add(from[1],origin[1]));
    // Original adds only XY world offset. Z and id word (+28) are not replaced.
    ray.words[2]=std::bit_cast<std::uint32_t>(from[2]);ray.words[3]=0;ray.words[7]=0;ray.words[11]=0;
    ray.words[8]=0x3f800000;ray.words[9]=0xffffffff;return true;
}
void raycast(const float* start,const float* end,RayHit& ray,bool second,ScenePair& scenes,
             Intersect intersect,const std::array<float,3>& origin){
    std::array<float,3> from,to;std::memcpy(from.data(),start,12);std::memcpy(to.data(),end,12);
    ray.words[19]=0xffffffff;ray.words[18]=0xffffffff;
    if(!prepare_ray(from.data(),to.data(),ray,origin))return;
    QueryContext context{0xffffffff,0xffffffff};IntersectArguments arguments{0x10000,0xffffffff,&context,nullptr,nullptr};
    auto& lock=scenes.locks[second?1:0];AcquireSRWLockShared(&lock);
    intersect(scenes.scenes[second?1:0],&ray,&arguments);ReleaseSRWLockShared(&lock);
}
std::uint32_t sample_indices(const std::uint32_t* indices,std::uint32_t count){
    const auto step=(count>>4)?count>>4:1u;std::uint32_t result=0;
    for(std::uint32_t i=0;i<count;i+=step)result=result*0x83u+indices[i];
    return result;
}
}
