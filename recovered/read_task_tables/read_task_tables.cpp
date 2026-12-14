#include "read_task_tables.hpp"
#include <algorithm>
#include <cstring>
namespace neptune::read_task_tables {
namespace {
namespace R=frame_reads;
std::int32_t signed32(std::uint32_t u){std::int32_t v;std::memcpy(&v,&u,4);return v;}
std::int64_t elapsed(std::int64_t a,std::int64_t b){auto bits=std::uint64_t(a)-std::uint64_t(b);std::int64_t v;std::memcpy(&v,&bits,8);return v;}
R::Primary* next(const R::Primary& n){return R::load<R::Primary*>(n,0x158);}
void reserve(R::Primary**& list,std::int32_t& capacity,std::int32_t count,const Memory& memory){
    if(capacity>=count)return;
    const auto grown=signed32(std::uint32_t(count)*2u+50u);
    const auto bytes=static_cast<std::size_t>(std::int64_t(grown))*8u;
    list=static_cast<R::Primary**>(list?memory.reallocate(memory.user,list,bytes):memory.allocate(memory.user,bytes));
    capacity=grown;
}
}
void prepare_primary(Primary& s,frame_reads::State& r,const Memory& memory){
    const auto time=r.time.milliseconds;s.expired=0;std::uint32_t count=0;
    for(unsigned i=0;i<64;++i){
        for(auto* n=s.buckets+i;n;n=next(*n)){
            if(!R::load<std::uint64_t>(*n,0))continue;
            if(R::load<std::uint32_t>(*n,0xc)+1u<r.cache.generation){R::store(*n,0,std::uint64_t(0));++s.expired;continue;}
            const bool due=!R::load<std::uint8_t>(*n,0x15)||elapsed(time,R::load<std::int64_t>(*n,0x68))>R::load<std::int64_t>(*n,0x70);
            R::store(*n,0x17,std::uint8_t(due));count+=due;
        }
    }
    s.due_count=signed32(count);if(!count)return;
    reserve(s.due,s.capacity,s.due_count,memory);
    std::size_t index=0;
    for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n))
        if(R::load<std::uint64_t>(*n,0)&&R::load<std::uint8_t>(*n,0x17))s.due[index++]=n;
}
void compact_primary(Primary& s,frame_reads::State& r,const Memory& memory){
    std::uint32_t count=0;
    for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n))count+=R::load<std::uint64_t>(*n,0)!=0;
    r.primary_count=signed32(count);if(!count)return;
    reserve(r.primary,s.all_capacity,r.primary_count,memory);
    std::size_t index=0;
    for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n))if(R::load<std::uint64_t>(*n,0))r.primary[index++]=n;
}
std::uint8_t begin_primary(Primary& s,frame_reads::State& r,const Memory& memory){
    if(s.generation_snapshot==r.cache.generation){s.active=0;return 0;}
    s.generation_snapshot=r.cache.generation;prepare_primary(s,r,memory);s.active=s.due_count!=0;
    if(s.due_count){s.phase=0;s.index=0;s.batch_size=static_cast<std::uint32_t>(std::max(2,s.due_count/30));}
    else if(s.expired)compact_primary(s,r,memory);
    return s.active;
}
}
