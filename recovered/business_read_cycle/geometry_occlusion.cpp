#include "geometry_occlusion.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle::geometry {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
template<std::size_t N>
void packet(const float* start,const float* points,std::int32_t* valid,RayPacket<N>& ray,
            bool second,ScenePair& scenes,OccludedPacket query,const std::array<float,3>& origin){
    std::array<float,3> from;std::memcpy(from.data(),start,12);
    bool any=false;
    for(std::size_t i=0;i<N;++i){
        if(valid[i]!=-1)continue;
        ray.words[18*N+i]=0xffffffff;ray.words[19*N+i]=0xffffffff;
        const float dx=sub(points[i*3],from[0]),dy=sub(points[i*3+1],from[1]),dz=sub(points[i*3+2],from[2]);
        ray.words[4*N+i]=std::bit_cast<std::uint32_t>(dx);
        ray.words[5*N+i]=std::bit_cast<std::uint32_t>(dy);
        ray.words[6*N+i]=std::bit_cast<std::uint32_t>(dz);
        const float length2=add(add(mul(dy,dy),mul(dx,dx)),mul(dz,dz));
        // COMISS threshold,length2 / JBE: unordered is accepted, not rejected.
        if(length2<std::bit_cast<float>(0x2b8cbcccu)){valid[i]=0;continue;}
        any=true;
        ray.words[i]=std::bit_cast<std::uint32_t>(add(from[0],origin[0]));
        ray.words[N+i]=std::bit_cast<std::uint32_t>(add(from[1],origin[1]));
        ray.words[2*N+i]=std::bit_cast<std::uint32_t>(from[2]);ray.words[3*N+i]=0;
        ray.words[7*N+i]=0;ray.words[8*N+i]=0x3f800000;ray.words[9*N+i]=0xffffffff;ray.words[11*N+i]=0;
    }
    if(!any)return;
    QueryContext context{0xffffffff,0xffffffff};IntersectArguments arguments{0x10000,0xffffffff,&context,nullptr,nullptr};
    auto& lock=scenes.locks[second?1:0];AcquireSRWLockShared(&lock);
    query(valid,scenes.scenes[second?1:0],&ray,&arguments);ReleaseSRWLockShared(&lock);
    for(std::size_t i=0;i<N;++i){
        if(valid[i]==-1&&std::bit_cast<float>(ray.words[8*N+i])<0){ray.words[18*N+i]=0;ray.words[19*N+i]=0;}
    }
}
template<std::size_t N>
void group(const float* start,const float* points,int count,int offset,std::uint64_t& result,OcclusionContext& c,OccludedPacket query){
    alignas(64) std::array<std::int32_t,N> valid;
    RayPacket<N> ray;
    for(std::size_t i=0;i<N;++i)valid[i]=static_cast<int>(i)<count?-1:0;
    packet(start,points+offset*3,valid.data(),ray,false,c.scenes,query,c.publication.origin);
    for(int i=0;i<count;++i){if(ray.words[19*N+i]!=0xffffffff){valid[i]=0;result|=std::uint64_t{1}<<((offset+i)&63);}}
    packet(start,points+offset*3,valid.data(),ray,true,c.scenes,query,c.publication.origin);
    for(int i=0;i<count;++i){if(valid[i]!=0&&ray.words[19*N+i]!=0xffffffff)result|=std::uint64_t{1}<<((offset+i)&63);}
}
}
void occlude_one(const float* start,const float* end,RayHit& ray,bool second,ScenePair& scenes,
                 Occluded query,const std::array<float,3>& origin){
    std::array<float,3> from,to;std::memcpy(from.data(),start,12);std::memcpy(to.data(),end,12);
    ray.words[18]=0xffffffff;ray.words[19]=0xffffffff;
    if(!prepare_ray(from.data(),to.data(),ray,origin))return;
    QueryContext context{0xffffffff,0xffffffff};IntersectArguments arguments{0x10000,0xffffffff,&context,nullptr,nullptr};
    auto& lock=scenes.locks[second?1:0];AcquireSRWLockShared(&lock);
    query(scenes.scenes[second?1:0],&ray,&arguments);ReleaseSRWLockShared(&lock);
    if(std::bit_cast<float>(ray.words[8])<0){ray.words[18]=0;ray.words[19]=0;}
}
void occlude_four(const float* from,const float* to,std::int32_t* valid,RayPacket<4>& rays,bool second,
                  ScenePair& scenes,OccludedPacket query,const std::array<float,3>& origin){packet(from,to,valid,rays,second,scenes,query,origin);}
void occlude_eight(const float* from,const float* to,std::int32_t* valid,RayPacket<8>& rays,bool second,
                   ScenePair& scenes,OccludedPacket query,const std::array<float,3>& origin){packet(from,to,valid,rays,second,scenes,query,origin);}
void occlude_sixteen(const float* from,const float* to,std::int32_t* valid,RayPacket<16>& rays,bool second,
                     ScenePair& scenes,OccludedPacket query,const std::array<float,3>& origin){packet(from,to,valid,rays,second,scenes,query,origin);}
std::uint64_t occlusion_mask(const float* from,const float* points,std::int8_t count,OcclusionContext& c){
    if(!c.publication.enabled||!c.world_valid||!c.publication.ready)return 0;
    std::uint64_t result=0;int remaining=count,offset=0;
    do{
        if(remaining==1){
            RayHit ray;occlude_one(from,points+offset*3,ray,false,c.scenes,c.api.one,c.publication.origin);
            if(ray.words[19]==0xffffffff)occlude_one(from,points+offset*3,ray,true,c.scenes,c.api.one,c.publication.origin);
            if(ray.words[19]!=0xffffffff)result|=std::uint64_t{1}<<(offset&63);
            break;
        }
        if(remaining<=4){group<4>(from,points,remaining,offset,result,c,c.api.four);break;}
        if(remaining<=8){group<8>(from,points,remaining,offset,result,c,c.api.eight);break;}
        const int batch=remaining<16?remaining:16;
        group<16>(from,points,batch,offset,result,c,c.api.sixteen);offset+=batch;remaining-=batch;
    }while(remaining>0);
    return result;
}
}
