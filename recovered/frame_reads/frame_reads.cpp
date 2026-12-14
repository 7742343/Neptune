#include "frame_reads.hpp"
#include <algorithm>

namespace neptune::frame_reads {
namespace {
std::int64_t signed64(std::uint64_t x){std::int64_t v;std::memcpy(&v,&x,8);return v;}
std::int32_t signed32(std::uint32_t x){std::int32_t v;std::memcpy(&v,&x,4);return v;}
std::int64_t elapsed(std::int64_t a,std::int64_t b){return signed64(std::uint64_t(a)-std::uint64_t(b));}
std::int64_t interval(const Timing& t,std::uint64_t multiplier,std::int64_t limit){
    return std::min(signed64(std::uint64_t(t.frame_interval)*multiplier),limit);
}
void read(const Reader& r,std::uint64_t address,std::uint32_t bytes,void* out,std::uint32_t* transferred=nullptr){
    ++r.batch.count;memory::prepare_read(&r.batch.scatter,address,bytes,out,transferred,r.system);
}
void final_element(PointerChain& n,const Reader& r){
    const auto i=signed32(std::uint32_t(n.list_count)-1u);
    n.last_element=n.list+std::uint64_t(std::int64_t(i))*12u;
    read(r,n.last_element,12,n.result.data());
}
}
bool contains(const AddressCache& cache,std::uint64_t address){
    auto* p=cache.buckets+(((address>>3)*0xfffffff97f4a7c15ULL>>32)&15u);
    do {if(p->address==address)return cache.generation-1u<=p->generation;p=p->next;}while(p);
    return false;
}
void world(State& s,const Reader& r){
    auto& w=s.world;const auto object=w.object;w.scheduled=object!=0;
    if(!object){w.fallback_count=0;w.index_a=w.index_b=0xffffffff;return;}
    read(r,object+0x1dc,8,&w.pair,&w.pair_bytes);
    read(r,object+0x19c,4,&w.marker,&w.marker_bytes);
}
void camera(State& s,const Reader& r){
    auto& c=s.camera;const auto object=c.object;c.scheduled=object!=0;if(!object)return;
    read(r,object+0x474,12,c.position.data(),&c.transferred[0]);
    read(r,object+0xa24,12,c.rotation.data(),&c.transferred[1]);
    read(r,object+0x49c,4,&c.scalar,&c.transferred[2]);
    read(r,object+0xab0,8,&c.clock,&c.transferred[3]);
}
void status(State& s,const Reader& r){
    auto& x=s.status;const auto now=s.time.fast_ticks;
    x.due=elapsed(now,x.last)>interval(s.time,6,400000);if(!x.due)return;x.last=now;
    if(!x.object||!x.guard){x.scheduled=0;return;}x.scheduled=1;
    read(r,x.object+0xa9,1,&x.value);read(r,x.object+0x560,4,&x.scalar);
}
void entity(State& s,const Reader& r){
    auto& x=s.entity;
    if(x.disabled||!x.object||!x.guard){x.eligible=0;x.last=0;x.followup=0;return;}
    x.eligible=1;const auto now=s.time.fast_ticks;
    if(!x.immediate&&elapsed(now,x.last)<=interval(s.time,6,400000)){x.scheduled=0;return;}
    x.last=now;x.scheduled=1;read(r,x.object+0x1f8,8,&x.result);
}
void detail(State& s,const Reader& r){
    auto& x=s.detail;if(!x.object)return;const auto now=s.time.fast_ticks;
    x.scheduled=elapsed(now,x.last)>interval(s.time,14,1000000);if(!x.scheduled)return;x.last=now;
    read(r,x.object+0x660,1,&x.value,&x.value_bytes);
    read(r,x.object+0x768,8,&x.pointer,&x.pointer_bytes);
}
void controls(State& s,const Reader& r){
    auto& x=s.controls;x.scheduled=x.force||(x.ready_a&&x.ready_b_value());if(!x.scheduled)return;
    if(x.address_a)read(r,x.address_a,4,&x.value_a);
    if(x.address_b)read(r,x.address_b,4,&x.value_b);
}
void primary(State& s,const Reader& r){
    for(std::int32_t i=0;i<s.primary_count;++i){
        auto& p=*s.primary[i];
        if(load<std::uint8_t>(p,0x19))read(r,load<std::uint64_t>(p,0x90)+0x220,12,p.bytes.data()+0x28);
        if(load<std::uint8_t>(p,0x1a))read(r,load<std::uint64_t>(p,0)+0x834,4,p.bytes.data()+0x20);
    }
    auto* p=s.active_primary;const auto now=s.time.milliseconds;
    if(!p||!load<std::uint64_t>(*p,0))return;
    if(elapsed(now,load<std::int64_t>(*p,0xb0))>1000){
        read(r,load<std::uint64_t>(*p,0)+0x480,8,p->bytes.data()+0xa0);store(*p,0xb0,now);
    }
    const auto phase=load<std::uint8_t>(*p,0x99);
    if(phase==0){const auto base=load<std::uint64_t>(*p,0xa8);if(base)read(r,base+0x330,12,p->bytes.data()+0xb8);}
    else if(phase==1)read(r,load<std::uint64_t>(*p,0xb8),load<std::uint32_t>(*p,0xc0)*8u,p->bytes.data()+0xc8);
    read(r,load<std::uint64_t>(*p,0x90)+0x210,16,p->bytes.data()+0x48);
    const auto count=load<std::uint8_t>(*p,0x9a);
    for(unsigned i=0;i<count;++i){
        read(r,load<std::uint64_t>(*p,0xe8+i*8)+0x100,12,p->bytes.data()+0x108+i*12);
        read(r,load<std::uint64_t>(*p,0xe8+i*8)+0x48,4,p->bytes.data()+0x138+i*4);
        read(r,load<std::uint64_t>(*p,0xe8+i*8)+0x54,4,p->bytes.data()+0x148+i*4);
    }
}
void secondary(State& s,const Reader& r){
    auto count=s.secondary_count;
    for(std::int32_t i=0;i<count;++i){
        auto& p=*s.secondary[i];
        if(load<std::uint8_t>(p,0x10)&&load<std::uint8_t>(p,0xd)){
            read(r,load<std::uint64_t>(p,0x48)+0x220,12,p.bytes.data()+0x50);count=s.secondary_count;
        }
    }
}
void selection(State& s,const Reader& r){
    auto& x=s.selection;auto* actor=x.actor;
    if(x.blocked||!actor){x.scheduled=0;return;}
    const auto object=business::field<std::uint64_t>(*actor,0x160);
    if(!object||!contains(s.cache,object)||business::field<std::uint32_t>(*actor,0x168)){x.scheduled=0;return;}
    x.scheduled=1;if(object!=x.object){x.phase=0;x.ready=0;x.object=object;}
    read(r,x.object+0x550,8,&x.result);
}
void chains(State& s,const Reader& r){
    auto& x=s.chains;
    if((s.entity.immediate&&!x.blocked)||s.selection.scheduled)x.mode=2;
    else if(x.available_value())x.mode=1;
    else{x.mode=x.mask=x.active=0;return;}
    if(!x.active){
        if(elapsed(s.time.milliseconds,x.last)<(x.mode==2?0:500))return;
        if(!x.extra_root||!x.extra_count){x.last=s.time.milliseconds;x.result.fill(0);return;}
        x.nodes.fill({});x.snapshot_identity=x.source_identity;
        x.nodes[4].root=x.extra_root;for(unsigned i=0;i<4;++i)x.nodes[i].root=x.roots[i];x.active=1;
    }
    x.mask=0;
    for(unsigned iteration=0;iteration<2;++iteration){
        unsigned choice=5;std::uint8_t minimum=0xff;
        for(unsigned i=0;i<5;++i){
            const auto& n=x.nodes[i];
            if(!(x.mask&(1u<<i))&&n.root&&n.stage<(i==4?4:5)&&n.stage<minimum){minimum=n.stage;choice=i;}
        }
        if(choice==5)break;
        x.mask=std::uint8_t(x.mask|(1u<<choice));auto& n=x.nodes[choice];const auto stage=n.stage++;
        switch(stage){
        case 0:if(choice==4)read(r,n.root+0xc20,8,&n.level2);else read(r,n.root+0xc68,8,&n.level1);break;
        case 1:if(choice==4)read(r,n.level2+0x40,12,&n.level3);else read(r,n.level1+0x450,8,&n.level2);break;
        case 2:if(choice==4)read(r,n.level3+0x10,12,&n.list);else read(r,n.level2+0x40,12,&n.level3);break;
        case 3:if(choice==4)final_element(n,r);else read(r,n.level3+0x10,12,&n.list);break;
        case 4:final_element(n,r);break;
        }
    }
    if(!x.mask){x.result.fill(0);x.last=s.time.milliseconds;x.active=0;}
}
}
