#include "spatial_tasks.hpp"
#include <algorithm>
#include <cstring>
#include <smmintrin.h>
namespace neptune::spatial_tasks {
namespace {
namespace R=frame_reads;
std::int32_t signed32(std::uint32_t v){std::int32_t s;std::memcpy(&s,&v,4);return s;}
std::int64_t elapsed(std::int64_t a,std::int64_t b){auto v=std::uint64_t(a)-std::uint64_t(b);std::int64_t s;std::memcpy(&s,&v,8);return s;}
Node* next(const Node& n){return R::load<Node*>(n,0x40);}
template<class T>void reserve(T*& list,std::int32_t& capacity,std::int32_t count,const Memory& m){
    if(capacity>=count)return;
    const auto grown=signed32(std::uint32_t(count)*2u+50u);const auto bytes=static_cast<std::size_t>(std::int64_t(grown))*sizeof(T);
    list=static_cast<T*>(list?m.reallocate(m.user,list,bytes):m.allocate(m.user,bytes));capacity=grown;
}
std::int32_t cell(float v){
    // Exact original literal 0x3B5A740E, MULSS, ROUNDPS imm9, CVTTSS2SI.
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
    for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n)){
        if(!R::load<std::uint64_t>(*n,0))continue;
        if(R::load<std::uint32_t>(*n,8)+1u<frame.cache.generation){R::store(*n,0,std::uint64_t(0));++s.expired;continue;}
        const auto period=R::load<std::uint8_t>(*n,0xe)?6000:2000;
        const bool due=!R::load<std::uint8_t>(*n,0xc)||elapsed(now,R::load<std::int64_t>(*n,0x10))>period;
        R::store(*n,0xd,std::uint8_t(due));count+=due;
    }
    s.due_count=signed32(count);if(!count)return;reserve(s.due,s.capacity,s.due_count,m);
    std::size_t at=0;
    for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n))if(R::load<std::uint64_t>(*n,0)&&R::load<std::uint8_t>(*n,0xd))s.due[at++]=n;
}
void compact(State& s,reference_tasks::State& refs,const Memory& m){
    ++s.reference_generation;std::uint32_t count=0;
    for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n))if(R::load<std::uint64_t>(*n,0)){
        ++count;reference_tasks::insert(refs,R::load<std::uint64_t>(*n,0x30),&s.reference_generation,m);
    }
    const auto number=signed32(count);
    if(number){
        reserve(s.all,s.all_capacity,number,m);reserve(s.keys,s.key_capacity,number,m);
        std::size_t at=0;
        for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n))if(R::load<std::uint64_t>(*n,0)){
            s.all[at]=n;auto& k=s.keys[at++];k.x=cell(R::load<float>(*n,0x20));k.y=cell(R::load<float>(*n,0x24));k.z=cell(R::load<float>(*n,0x28));k.address=R::load<std::uint64_t>(*n,0);
        }
        auto** entries=s.all;auto* keys=s.keys;
        for(auto gap=number/2;gap;gap/=2)for(auto i=gap;i<number;++i){
            const Key saved=keys[i];auto* entry=entries[i];auto j=i;
            while(j>=gap&&less(saved,keys[j-gap])){keys[j]=keys[j-gap];entries[j]=entries[j-gap];j-=gap;}
            keys[j]=saved;entries[j]=entry;
        }
    }
    s.all_count=number;
}
std::uint8_t begin(State& s,frame_reads::State& frame,reference_tasks::State& refs,const Memory& m){
    if(s.generation_snapshot==frame.cache.generation){s.active=0;return 0;}
    s.generation_snapshot=frame.cache.generation;prepare(s,frame,m);s.active=s.due_count!=0;
    if(s.due_count){s.phase=0;s.index=0;s.batch_size=static_cast<std::uint32_t>(std::max(2,s.due_count/30));}
    else if(s.expired)compact(s,refs,m);
    return s.active;
}
}
