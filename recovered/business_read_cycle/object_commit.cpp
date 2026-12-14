#include "object_commit.hpp"
#include "transform_math.hpp"
#include <bit>
#include <cstring>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T value(const void* p,std::size_t offset){T result;std::memcpy(&result,static_cast<const std::uint8_t*>(p)+offset,sizeof(result));return result;}
std::uint8_t* at(ObjectState& s,std::uint32_t r){return r>=0x2a4e92?s.requested_suffix.data()+r-0x2a4e92:s.requested_prefix.data()+r-0x2a4d30;}
template<class T>T get(ObjectState& s,std::uint32_t r){return value<T>(at(s,r),0);}
template<class T>void put(ObjectState& s,std::uint32_t r,T v){std::memcpy(at(s,r),&v,sizeof(v));}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float length(float x,float y,float z){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(add(add(mul(x,x),mul(y,y)),mul(z,z)))));}
bool valid_transform(ObjectState& s,std::uint32_t position,std::uint32_t scale){
    if(!(300.0f>length(get<float>(s,position),get<float>(s,position+4),get<float>(s,position+8))))return false;
    return 0.1f>length(sub(1,get<float>(s,scale)),sub(1,get<float>(s,scale+4)),sub(1,get<float>(s,scale+8)));
}
void publish(business::FrameEntryView e,ObjectState& s){
    if(e.requested_object!=e.previous_object)e.ready_snapshot=0;
    e.previous_object=e.requested_object;
    s.previous_config[0]=e.category_readable;s.previous_config[1]=e.category_special;
    s.previous_config[2]=e.category_alternate;s.previous_config[3]=e.category;
    std::memcpy(s.previous_config.data()+4,s.requested_padding.data(),3);
    std::memcpy(s.previous_config.data()+7,s.requested_prefix.data(),s.requested_prefix.size());
    e.ready=1;s.request_retries=0;
}
}
std::int32_t find_bone_index(std::uint64_t root,std::uint64_t name,const object_catalog::Remote& r){
    std::array<std::uint8_t,0x4c> header;
    if(!r.read(r.handle(),r.process(),root+0x1b8,header.data(),0x4c,nullptr,0))return -2;
    if(value<std::uint32_t>(header.data(),8)==value<std::uint32_t>(header.data(),0x34))return -3;
    auto table=value<std::uint64_t>(header.data(),0x40);if(!table)table=value<std::uint64_t>(header.data(),0x38);
    if(!table)return -4;
    const auto bucket=(std::uint32_t(name)+std::uint32_t(name>>32))&(value<std::uint32_t>(header.data(),0x48)-1u);
    std::int32_t index;
    if(!r.read(r.handle(),r.process(),table+std::uint64_t(bucket)*4,&index,4,nullptr,0))return -5;
    while(index!=-1){
        std::array<std::uint8_t,24> node;
        const auto source=value<std::uint64_t>(header.data(),0)+std::uint64_t(std::int64_t(index))*24;
        if(!r.read(r.handle(),r.process(),source,node.data(),24,nullptr,0))return -6;
        if(value<std::uint64_t>(node.data(),0)==name)return value<std::int32_t>(node.data(),8);
        const auto next=value<std::int32_t>(node.data(),16);if(next==index)return -7;index=next;
    }
    return -1;
}
void object_commit(business::FrameEntryView e,ObjectState& s,ObjectCommitScratch& scratch,const object_catalog::Remote& remote){
    auto pending=e.pending;if(!pending)return;
    if(!e.request_valid){
        ++s.request_retries;if(s.request_retries==6){s.request_retries=0;e.ready=0;e.ready_snapshot=0;}
        e.pending=0;return;
    }
    if(!e.category_readable){
        if(e.requested_object!=e.previous_object)e.ready_snapshot=0;
        e.previous_object=e.requested_object;s.previous_config[3]=e.category;s.previous_config[0]=0;
        e.pending=0;s.request_retries=0;e.ready=1;return;
    }
    const auto fail=[&](){put<std::uint8_t>(s,0x2a4ed0,0);e.pending=0;pending=0;};
    switch(e.request_phase){
    case 0:e.request_phase=1;break;
    case 1:
        if(get<std::int32_t>(s,0x2a4f68)>0)e.request_phase=2;
        else if(get<std::int32_t>(s,0x2a4f50)>0)e.request_phase=3;
        else fail();
        break;
    case 2:
        if(get<std::int32_t>(s,0x2a4f68)<=0&&get<std::int32_t>(s,0x2a4f50)<=0)fail();
        else {
            put(s,0x2a5290,get<std::uint32_t>(s,0x2a4f68)+get<std::uint32_t>(s,0x2a4f50));
            put<std::uint32_t>(s,0x2a5294,0);e.request_phase=3;
        }
        break;
    case 3:
        if(get<std::uint64_t>(s,0x2a4ec8)!=get<std::uint64_t>(s,0x2a5298)){
            const auto next=get<std::uint32_t>(s,0x2a5294)+1u;put(s,0x2a5294,next);
            if(next==get<std::uint32_t>(s,0x2a5290))fail();
        }else if(!valid_transform(s,0x2a52a8,0x2a52c0))fail();
        else {
            float angles[3],rotation[4];std::memcpy(angles,at(s,0x2a52b4),12);
            transform_math::euler_quaternion(angles,rotation);std::memcpy(at(s,0x2a4f04),rotation,16);
            std::memcpy(at(s,0x2a4f14),at(s,0x2a52a8),12);std::memcpy(at(s,0x2a4f24),at(s,0x2a52c0),12);
            auto index=find_bone_index(get<std::uint64_t>(s,0x2a4f40),get<std::uint64_t>(s,0x2a52a0),remote);
            put(s,0x2a52d0,index);
            if(index<0||index>std::bit_cast<std::int32_t>(get<std::uint32_t>(s,0x2a4f3c)-1u))put<std::int32_t>(s,0x2a52d0,0);
            pending=e.pending;e.request_phase=4;
        }
        break;
    case 4:put<std::uint8_t>(s,0x2a4ed0,valid_transform(s,0x2a4ee4,0x2a4ef4));e.pending=0;pending=0;break;
    default:break;
    }
    if(pending)return;
    if(get<std::uint8_t>(s,0x2a4ed0)){
        float first[12],second[12];std::memcpy(first,at(s,0x2a4f04),48);std::memcpy(second,at(s,0x2a4ed4),48);
        transform_math::compose(scratch.transform.data(),first,second);std::memcpy(at(s,0x2a4d40),scratch.transform.data(),48);
    }else {
        constexpr float identity[]={0,0,0,1,0,0,0,0,1,1,1,0};std::memcpy(at(s,0x2a4d40),identity,48);
    }
    publish(e,s);
}
void object_commit(business::FrameEntry& e,ObjectState& s,ObjectCommitScratch& q,const object_catalog::Remote& r){object_commit(business::FrameEntryView{e},s,q,r);}
}
