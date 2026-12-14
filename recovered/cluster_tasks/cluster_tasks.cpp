#include "cluster_tasks.hpp"
#include <algorithm>
#include <cstring>
#include <smmintrin.h>
namespace neptune::cluster_tasks {
namespace {
namespace R=frame_reads;
std::int32_t signed32(std::uint32_t v){std::int32_t s;std::memcpy(&s,&v,4);return s;}
std::int64_t elapsed(std::int64_t a,std::int64_t b){auto v=std::uint64_t(a)-std::uint64_t(b);std::int64_t s;std::memcpy(&s,&v,8);return s;}
Node* next(const Node& n){return R::load<Node*>(n,0xc0);}
template<class T>void reserve(T*& list,std::int32_t& capacity,std::int32_t index,const Memory& m){
    if(index<capacity)return;
    capacity=signed32(std::uint32_t(capacity)*2u+100u);
    list=static_cast<T*>(m.reallocate(m.user,list,static_cast<std::size_t>(std::int64_t(capacity))*sizeof(T)));
}
std::int32_t cell(float v){
    const auto factor=_mm_castsi128_ps(_mm_cvtsi32_si128(0x3b5a740e));
    return _mm_cvttss_si32(_mm_round_ps(_mm_mul_ss(_mm_set_ss(v),factor),9));
}
bool less(const Key& a,const Key& b){
    if(a.x!=b.x)return a.x<b.x;
    if(a.y!=b.y)return a.y<b.y;
    if(a.z!=b.z)return a.z<b.z;
    return a.address<b.address;
}
}
void prepare(State& s,frame_reads::State& frame,const Memory& m){
    const auto now=frame.time.milliseconds;std::uint32_t count=0;s.expired=0;
    for(unsigned i=0;i<256;++i)for(auto* n=s.buckets+i;n;n=next(*n)){
        if(!R::load<std::uint64_t>(*n,0))continue;
        if(R::load<std::uint32_t>(*n,8)+1u<frame.cache.generation){R::store(*n,0,std::uint64_t(0));++s.expired;continue;}
        std::uint8_t initial=1;
        if(R::load<std::uint8_t>(*n,0xc)&&R::load<std::uint8_t>(*n,0xf)){
            if(elapsed(now,R::load<std::int64_t>(*n,0x18))<=2000){R::store(*n,0xd,std::uint8_t(0));continue;}
            initial=0;
        }
        R::store(*n,0xd,std::uint8_t(1));R::store(*n,0x10,initial);
        reserve(s.due,s.capacity,signed32(count),m);s.due[count++]=n;
    }
    s.due_count=signed32(count);
}
void compact(State& s,reference_tasks::State& refs,const Memory& m){
    ++s.reference_generation;s.reference_count=0;std::uint32_t count=0;
    for(unsigned i=0;i<256;++i)for(auto* n=s.buckets+i;n;n=next(*n)){
        if(!R::load<std::uint64_t>(*n,0)||!R::load<std::uint8_t>(*n,0xc))continue;
        const auto number=R::load<std::int32_t>(*n,0xb8);
        s.reference_count=signed32(std::uint32_t(s.reference_count)+std::uint32_t(number));
        for(std::int32_t j=0;j<number;++j)reference_tasks::insert(refs,R::load<std::uint64_t*>(*n,0x70)[j],&s.reference_generation,m);
        reserve(s.all,s.all_capacity,signed32(count),m);reserve(s.keys,s.key_capacity,signed32(count),m);
        s.all[count]=n;auto& k=s.keys[count++];
        if(number>0){const auto* xyz=R::load<float*>(*n,0x78);k.x=cell(xyz[0]);k.y=cell(xyz[1]);k.z=cell(xyz[2]);}
        else{k.x=0;k.y=0;k.z=0;}
        k.address=R::load<std::uint64_t>(*n,0);
    }
    const auto number=signed32(count);auto** entries=s.all;auto* keys=s.keys;
    for(auto gap=number/2;gap>0;gap/=2)for(auto i=gap;i<number;++i){
        const Key saved=keys[i];auto* entry=entries[i];auto j=i;
        while(j>=gap&&less(saved,keys[j-gap])){keys[j]=keys[j-gap];entries[j]=entries[j-gap];j-=gap;}
        keys[j]=saved;entries[j]=entry;
    }
    s.all_count=number;
}
std::uint8_t begin(State& s,frame_reads::State& frame,reference_tasks::State& refs,const Memory& m){
    if(s.generation_snapshot==frame.cache.generation)return 0;
    s.generation_snapshot=frame.cache.generation;prepare(s,frame,m);
    if(!s.due_count){if(s.expired)compact(s,refs,m);return 0;}
    s.phase=0;s.index=0;
    const auto quotient=std::int64_t(2000000)/frame.time.frame_interval;
    s.secondary_index=0;s.tertiary_index=0;
    const auto divisor=signed32(std::uint32_t(quotient)+1u);
    // Preserve both original signed divisions, including hardware divide errors.
    s.batch_size=static_cast<std::uint32_t>(std::max(2,s.due_count/divisor));
    s.started=s.frame_clock;return 1;
}
}
