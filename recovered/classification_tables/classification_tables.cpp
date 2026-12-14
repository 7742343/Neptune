#include "classification_tables.hpp"
#include <cstring>
namespace neptune::classification_tables {
namespace {
using frame_reads::load;using frame_reads::store;
template<std::size_t N>using Node=frame_reads::Record<N>;
std::size_t hash(std::uint64_t address,std::uint64_t factor,std::size_t mask){return (((address>>3)*factor)>>32)&mask;}
template<std::size_t N>Node<N>* next(Node<N>* p){return load<Node<N>*>(*p,N-8);}
template<std::size_t N>Node<N>* find(Node<N>* p,std::uint64_t key){for(;p;p=next(p))if(load<std::uint64_t>(*p,0)==key)return p;return nullptr;}
template<std::size_t N>Node<N>* append(Node<N>* p,const Memory& m){auto* n=next(p);if(!n){n=static_cast<Node<N>*>(m.allocate(m.user,N));store(*p,N-8,n);store<std::uint64_t>(*n,0,0);store<Node<N>*>(*n,N-8,nullptr);}return n;}
bool expired(std::uint32_t old,std::uint32_t generation){return old+1u<generation;}
object_catalog::Entry* metadata(const Catalog& c,std::uint32_t key){return object_catalog::lookup(c.state,key,c.remote,c.memory);}
void construct_auxiliary(Node<0x80>& n,std::uint8_t kind,std::uint32_t key,const Catalog& c){
    store(n,0xc,key);store<std::uint8_t>(n,0x11,0);store<std::uint8_t>(n,0x1a,0);store(n,0x10,kind);
    store(n,0x13,std::uint8_t(kind!=0x11));store(n,0x14,std::uint8_t(kind==0x13||kind==0x10));
    store(n,0x15,std::uint8_t(std::uint8_t(kind-0x14)<=1));store(n,0x16,std::uint8_t(std::uint8_t(kind-0xf)<=1));
    if(load<std::uint8_t>(n,0x16))store(n,0x1c,std::uint32_t(metadata(c,key)->reserved_08));
    store(n,0x17,std::uint8_t(kind==0x10));store(n,0x18,std::uint8_t(metadata(c,key)->reserved_08));
    store(n,0x19,std::uint8_t(load<std::uint8_t>(n,0x16)||std::uint8_t(kind-0xa)<=3));
}
void construct_primary(Node<0x160>& n,std::uint64_t address,std::uint8_t kind,std::uint32_t key,std::uint32_t generation,const Catalog& c){
    store(n,0,address);store(n,8,key);store(n,0x14,kind);store<std::uint16_t>(n,0x15,0x100);store<std::uint8_t>(n,0x18,0);store<std::uint64_t>(n,0x90,0);
    switch(kind){
    case 30:case 31:case 36:
        store<std::uint16_t>(n,0x19,1);store<std::uint64_t>(n,0x34,0);store<std::uint32_t>(n,0x3c,0);store<std::uint64_t>(n,0x78,0);store<std::uint64_t>(n,0x70,2000);store<std::uint32_t>(n,0x10,0xffffffff);break;
    case 32:case 33:case 34:
        store<std::uint16_t>(n,0x19,0);store<std::uint64_t>(n,0x70,1000);store(n,0x10,std::uint32_t(metadata(c,key)->reserved_08));break;
    case 35:{
        store<std::uint16_t>(n,0x19,0);store<std::uint64_t>(n,0x70,2000);auto value=std::uint32_t(metadata(c,key)->reserved_08>>32);store(n,0x10,value?value:0xffffffffu);break;
    }
    case 37:{
        auto* entry=metadata(c,key);store<std::uint8_t>(n,0x19,1);store<std::uint64_t>(n,0x78,0);store<std::uint64_t>(n,0x34,0);store<std::uint32_t>(n,0x3c,0);
        const auto flags=entry->reserved_06;store(n,0x1c,std::uint8_t(flags&1));store(n,0x1a,std::uint8_t(flags&1));store<std::uint64_t>(n,0x80,0);
        store<std::uint32_t>(n,0x24,0x461c4000);store<std::uint64_t>(n,0x70,500);store<std::uint32_t>(n,0x10,0xffffffff);
        store(n,0x1b,std::uint8_t((flags>>3)&1));store(n,0x1d,std::uint8_t((flags>>4)&1));break;
    }
    }
    store(n,0xc,generation);
}
void clear_cluster(Node<0xc8>& n,bool fresh){
    store<std::uint8_t>(n,0xc,0);store<std::uint8_t>(n,0x80,0);store<std::uint64_t>(n,0x88,0);store<std::uint32_t>(n,0x40,0);
    if(fresh){store<std::uint8_t>(n,0xf,0);store<std::uint64_t>(n,0x20,0);}
    const auto bytes=load<std::int32_t>(n,0xbc);auto* data=load<void*>(n,0xb0);if(bytes&&data)std::memset(data,0,static_cast<std::size_t>(std::int64_t(bytes)));
}
void clear_secondary(Node<0x90>& n,std::uint8_t kind){
    store<std::uint8_t>(n,0xd,0);store(n,0x10,std::uint8_t(kind>=26&&kind<=28));store<std::uint64_t>(n,0x5c,0);store<std::uint32_t>(n,0x64,0);store<std::uint64_t>(n,0x20,0);store<std::uint8_t>(n,0x11,0);
}
}
void auxiliary(Tables& t,std::uint64_t key,std::uint8_t kind,std::uint32_t id,const Catalog& c){
    const auto generation=t.frame.cache.generation;auto* bucket=t.auxiliary.buckets+hash(key,0xfffffff97f4a7c15ull,63);auto* n=find(bucket,key);
    if(n){if(load<std::uint8_t>(*n,0x10)!=kind||load<std::uint32_t>(*n,0xc)!=id||expired(load<std::uint32_t>(*n,8),generation))construct_auxiliary(*n,kind,id,c);}
    else{n=bucket;while(load<std::uint64_t>(*n,0))n=append(n,c.memory);store(*n,0,key);construct_auxiliary(*n,kind,id,c);}
    store(*n,8,generation);
}
void address(Tables& t,std::uint64_t key,const Memory& m){
    auto* n=t.frame.cache.buckets+hash(key,0xfffffff97f4a7c15ull,15);const auto generation=t.frame.cache.generation;
    while(n->address!=key){if(!n->address||n->generation<generation-1u){n->address=key;break;}
        if(!n->next){n->next=static_cast<frame_reads::CacheNode*>(m.allocate(m.user,sizeof(frame_reads::CacheNode)));n->next->address=0;n->next->next=nullptr;}n=n->next;
    }
    n->generation=generation;
}
void spatial(Tables& t,std::uint64_t key,const Memory& m){
    const auto generation=t.frame.cache.generation;auto* bucket=t.spatial.buckets+hash(key,0xfffffff97f4a7c15ull,63);auto* n=find(bucket,key);
    if(!n){n=bucket;while(load<std::uint64_t>(*n,0)&&!expired(load<std::uint32_t>(*n,8),generation))n=append(n,m);store(*n,0,key);store<std::uint8_t>(*n,0xc,0);store<std::uint8_t>(*n,0xe,0);}
    else if(expired(load<std::uint32_t>(*n,8),generation)){store<std::uint8_t>(*n,0xc,0);store<std::uint8_t>(*n,0xe,0);}
    store(*n,8,generation);
}
void cluster(Tables& t,std::uint64_t key,const Memory& m){
    const auto generation=t.frame.cache.generation;auto* bucket=t.cluster.buckets+hash(key,0xffffffb97f4a7c15ull,255);auto* n=find(bucket,key);
    if(!n){n=bucket;while(load<std::uint64_t>(*n,0)&&!expired(load<std::uint32_t>(*n,8),generation)){
            if(!next(n)){auto* fresh=append(n,m);store<std::uint32_t>(*fresh,0xbc,0);store<std::uint8_t>(*fresh,0xf,0);store<std::uint8_t>(*fresh,0x80,0);store<std::uint64_t>(*fresh,0x88,0);store<std::uint64_t>(*fresh,0x20,0);store<std::uint32_t>(*fresh,0x40,0);}n=next(n);
        }store(*n,0,key);clear_cluster(*n,true);
    }else if(expired(load<std::uint32_t>(*n,8),generation))clear_cluster(*n,false);
    store(*n,8,generation);
}
void secondary(Tables& t,std::uint64_t key,std::uint8_t kind,const Memory& m){
    const auto generation=t.frame.cache.generation;auto* bucket=t.secondary.buckets+hash(key,0xfffffff97f4a7c15ull,31);auto* n=find(bucket,key);
    if(!n){n=bucket;while(load<std::uint64_t>(*n,0)&&!expired(load<std::uint32_t>(*n,8),generation)){if(!next(n))store<std::uint32_t>(*append(n,m),0x84,0);n=next(n);}store(*n,0,key);store(*n,0xc,kind);clear_secondary(*n,kind);}
    else if(load<std::uint8_t>(*n,0xc)!=kind||expired(load<std::uint32_t>(*n,8),generation)){store(*n,0xc,kind);clear_secondary(*n,kind);}
    store(*n,8,generation);
}
void primary(Tables& t,std::uint64_t key,std::uint8_t kind,std::uint32_t id,const Catalog& c){
    const auto generation=t.frame.cache.generation;auto* bucket=t.primary.buckets+hash(key,0xfffffff97f4a7c15ull,63);auto* n=find(bucket,key);
    if(!n){n=bucket;while(load<std::uint64_t>(*n,0)&&!expired(load<std::uint32_t>(*n,0xc),generation))n=append(n,c.memory);construct_primary(*n,key,kind,id,generation,c);}
    else if(load<std::uint32_t>(*n,8)!=id||load<std::uint8_t>(*n,0x14)!=kind||expired(load<std::uint32_t>(*n,0xc),generation))construct_primary(*n,key,kind,id,generation,c);
    else store(*n,0xc,generation);
}
void dispatch(Tables& t,std::uint64_t key,std::uint64_t value,const Catalog& c){
    const auto kind=std::uint8_t(value>>32);const auto id=std::uint32_t(value);
    if(kind==5)address(t,key,c.memory);
    else if(kind>=10&&kind<=21)auxiliary(t,key,kind,id,c);
    else if(kind==23)spatial(t,key,c.memory);
    else if(kind==24)cluster(t,key,c.memory);
    else if(kind>=25&&kind<=29)secondary(t,key,kind,c.memory);
    else if(kind>=30&&kind<=37)primary(t,key,kind,id,c);
}
}
