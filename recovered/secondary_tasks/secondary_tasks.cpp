#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "secondary_tasks.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::secondary_tasks {
namespace {
namespace R=frame_reads;
std::int32_t signed32(std::uint32_t v){std::int32_t s;std::memcpy(&s,&v,4);return s;}
std::int64_t elapsed(std::int64_t a,std::int64_t b){auto v=std::uint64_t(a)-std::uint64_t(b);std::int64_t s;std::memcpy(&s,&v,8);return s;}
Node* next(const Node& n){return R::load<Node*>(n,0x88);}
void reserve(Node**& list,std::int32_t& capacity,std::int32_t count,const Memory& m){
    if(capacity>=count)return;
    const auto grown=signed32(std::uint32_t(count)*2u+25u);const auto bytes=static_cast<std::size_t>(std::int64_t(grown))*sizeof(Node*);
    list=static_cast<Node**>(list?m.reallocate(m.user,list,bytes):m.allocate(m.user,bytes));capacity=grown;
}
void sort(Node** list,std::size_t count){
    // Captured import 5EAB70 -> ntdll!qsort. Preserve this system routine's
    // equal-key order and comparator contract, rather than substitute std::sort.
    using Qsort=void (__cdecl*)(void*,std::size_t,std::size_t,int (__cdecl*)(const void*,const void*));
    const auto address=GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"qsort");
    Qsort function=nullptr;static_assert(sizeof(address)==sizeof(function));std::memcpy(&function,&address,sizeof(function));
    if(!function)std::abort();
    function(list,count,sizeof(Node*),compare);
}
}
int compare(const void* pa,const void* pb){
    const auto& a=**static_cast<Node* const*>(pa);const auto& b=**static_cast<Node* const*>(pb);
    const auto ax=_mm_set_ss(R::load<float>(a,0x50)),ay=_mm_set_ss(R::load<float>(a,0x54)),az=_mm_set_ss(R::load<float>(a,0x58));
    const auto bx=_mm_set_ss(R::load<float>(b,0x50)),by=_mm_set_ss(R::load<float>(b,0x54)),bz=_mm_set_ss(R::load<float>(b,0x58));
    // Ordered equality is necessary: UCOMISS unordered must not return zero.
    if((_mm_movemask_ps(_mm_cmpeq_ss(ax,bx))&1)&&(_mm_movemask_ps(_mm_cmpeq_ss(ay,by))&1)&&(_mm_movemask_ps(_mm_cmpeq_ss(az,bz))&1))return 0;
    const auto da=_mm_add_ss(_mm_add_ss(_mm_mul_ss(ay,ay),_mm_mul_ss(ax,ax)),_mm_mul_ss(az,az));
    const auto db=_mm_add_ss(_mm_add_ss(_mm_mul_ss(by,by),_mm_mul_ss(bx,bx)),_mm_mul_ss(bz,bz));
    return _mm_comigt_ss(db,da)?-1:1;
}
void prepare(State& s,frame_reads::State& frame,const Memory& m){
    const auto now=frame.time.milliseconds;std::uint32_t count=0;s.expired=0;
    for(unsigned i=0;i<32;++i)for(auto* n=s.buckets+i;n;n=next(*n)){
        if(!R::load<std::uint64_t>(*n,0))continue;
        if(R::load<std::uint32_t>(*n,8)+1u<frame.cache.generation){R::store(*n,0,std::uint64_t(0));++s.expired;continue;}
        const bool due=!R::load<std::uint8_t>(*n,0xd)||elapsed(now,R::load<std::int64_t>(*n,0x18))>2000;
        R::store(*n,0xe,std::uint8_t(due));count+=due;
    }
    s.due_count=signed32(count);if(!count)return;reserve(s.due,s.capacity,s.due_count,m);
    std::size_t at=0;
    for(unsigned i=0;i<32;++i)for(auto* n=s.buckets+i;n;n=next(*n))if(R::load<std::uint64_t>(*n,0)&&R::load<std::uint8_t>(*n,0xe))s.due[at++]=n;
}
void compact(State& s,frame_reads::State& frame,reference_tasks::State& refs,const Memory& m){
    ++s.reference_generation;s.reference_count=0;std::uint32_t count=0;
    for(unsigned i=0;i<32;++i)for(auto* n=s.buckets+i;n;n=next(*n))if(R::load<std::uint64_t>(*n,0)){
        ++count;const auto number=R::load<std::int32_t>(*n,0x80);
        s.reference_count=signed32(std::uint32_t(s.reference_count)+std::uint32_t(number));
        for(std::int32_t j=0;j<number;++j)reference_tasks::insert(refs,R::load<std::uint64_t*>(*n,0x78)[j],&s.reference_generation,m);
    }
    frame.secondary_count=signed32(count);if(!count)return;reserve(frame.secondary,s.all_capacity,frame.secondary_count,m);
    std::size_t at=0;
    for(unsigned i=0;i<32;++i)for(auto* n=s.buckets+i;n;n=next(*n))if(R::load<std::uint64_t>(*n,0)&&R::load<std::uint8_t>(*n,0xc)!=0x1d)frame.secondary[at++]=n;
    const auto unsorted=at;
    for(unsigned i=0;i<32;++i)for(auto* n=s.buckets+i;n;n=next(*n))if(R::load<std::uint64_t>(*n,0)&&R::load<std::uint8_t>(*n,0xc)==0x1d)frame.secondary[at++]=n;
    sort(frame.secondary+unsorted,at-unsorted);
}
std::uint8_t begin(State& s,frame_reads::State& frame,reference_tasks::State& refs,const Memory& m){
    if(s.generation_snapshot==frame.cache.generation){s.active=0;return 0;}
    s.generation_snapshot=frame.cache.generation;prepare(s,frame,m);s.active=s.due_count!=0;
    if(s.due_count){s.phase=0;s.index=0;s.batch_size=static_cast<std::uint32_t>(std::max(2,s.due_count/30));}
    else if(s.expired)compact(s,frame,refs,m);
    return s.active;
}
}
