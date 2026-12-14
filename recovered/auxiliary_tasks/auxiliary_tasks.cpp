#include "auxiliary_tasks.hpp"
#include <cstring>
namespace neptune::auxiliary_tasks {
namespace {
namespace R=frame_reads;
std::int32_t signed32(std::uint32_t u){std::int32_t v;std::memcpy(&v,&u,4);return v;}
std::int64_t elapsed(std::int64_t a,std::int64_t b){auto bits=std::uint64_t(a)-std::uint64_t(b);std::int64_t v;std::memcpy(&v,&bits,8);return v;}
Node* next(const Node& n){return R::load<Node*>(n,0x78);}
void reserve(Node**& list,std::int32_t& capacity,std::int32_t count,const Memory& m){
    if(capacity>=count)return;
    const auto grown=signed32(std::uint32_t(count)*3u)/2+16;
    const auto bytes=static_cast<std::size_t>(std::int64_t(grown))*8u;
    list=static_cast<Node**>(list?m.reallocate(m.user,list,bytes):m.allocate(m.user,bytes));capacity=grown;
}
business::Actor* lookup(business::ActorTable& actors,std::uint64_t address){
    const auto hash=((address>>3)*0xfffffff97f4a7c15ull)>>32;
    auto* actor=actors.buckets+(hash&63);
    for(;actor;actor=actor->next)if(actor->active&&business::field<std::uint64_t>(*actor,8)==address)return actor;
    return nullptr;
}
void clear_mark(void*,business::Actor& a){reinterpret_cast<std::uint8_t*>(&a)[0x88]=0;} // 32FC8
void prune(void*,business::Actor& a){if(!business::field<std::uint8_t>(a,0x88))a.active=0;} // 3333C
}
void prepare(State& s,frame_reads::State& r,const Memory& m){
    const auto time=r.time.milliseconds;s.expired=0;std::uint32_t count=0;
    for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n)){
        if(!R::load<std::uint64_t>(*n,0))continue;
        if(R::load<std::uint32_t>(*n,8)+1u<r.cache.generation){R::store(*n,0,std::uint64_t(0));++s.expired;continue;}
        const auto period=R::load<std::uint8_t>(*n,0x13)?2000:1000;
        const bool due=!R::load<std::uint8_t>(*n,0x11)||!R::load<std::uint8_t>(*n,0x1a)||elapsed(time,R::load<std::int64_t>(*n,0x70))>period;
        R::store(*n,0x12,std::uint8_t(due));count+=due;
    }
    s.due_count=signed32(count);if(!count)return;reserve(s.due,s.capacity,s.due_count,m);
    std::size_t at=0;
    for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n))if(R::load<std::uint64_t>(*n,0)&&R::load<std::uint8_t>(*n,0x12))s.due[at++]=n;
}
void compact(State& s,business::ActorTable& actors,const Memory& m){
    s.selected=0;business::visit(actors,{nullptr,clear_mark});std::uint32_t count=0;
    for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n)){
        const auto address=R::load<std::uint64_t>(*n,0);if(!address)continue;
        if(R::load<std::uint8_t>(*n,0x40)==2)s.selected=address;
        if(auto* actor=lookup(actors,address))reinterpret_cast<std::uint8_t*>(actor)[0x88]=1;
        ++count;
    }
    business::visit(actors,{nullptr,prune});s.all_count=signed32(count);if(!count)return;
    reserve(s.all,s.all_capacity,s.all_count,m);std::size_t at=0;
    for(unsigned i=0;i<64;++i)for(auto* n=s.buckets+i;n;n=next(*n))if(R::load<std::uint64_t>(*n,0))s.all[at++]=n;
}
std::uint8_t begin(State& s,frame_reads::State& r,business::ActorTable& actors,const Memory& m){
    if(s.generation_snapshot==r.cache.generation||!s.enabled)return 0;
    s.generation_snapshot=r.cache.generation;prepare(s,r,m);
    if(s.due_count){s.phase=0;s.index=0;return 1;}
    if(s.expired)compact(s,actors,m);
    return 0;
}
}
