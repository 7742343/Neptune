#include "split_task_stages.hpp"
#include <algorithm>
#include <cstring>
namespace neptune::split_task_stages {
namespace {
std::int32_t signed32(std::uint32_t v){std::int32_t r;std::memcpy(&r,&v,4);return r;}
bool pointer(std::uint64_t v){return !(v&0xffff800000000007ull)&&(v&0x7fffffff0000ull);}
std::size_t hash(std::uint64_t v){return (((v>>3)*0xfffff9b97f4a7c15ull)>>32)&4095;}
std::uint32_t decode(std::uint32_t value){const auto x=value^0xf6a4e94cu;return ((x>>15)|(x<<17))^((x&0xffff8000u)<<1)^0xa7c3c78bu;}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t size,void* out){++r.batch.count;memory::prepare_read(&r.batch.scatter,address,size,out,nullptr,r.system);}
}
std::uint64_t lookup(read_tasks::State& tasks,State& s,std::uint32_t generation,std::uint64_t key){
    for(auto* n=s.cache+hash(key);n;n=n->next){
        if(!std::uint32_t(n->value)||n->address!=key)continue;
        if(n->generation<generation-1u)n->value&=0xffffffff00000000ull;
        else if(n->split_generation!=tasks.split.generation&&signed32(tasks.split.phase)<signed32(tasks.split.batch_size)){n->value&=0xffffffff00000000ull;++tasks.split.phase;}
        else n->generation=generation;
        return n->value;
    }
    return 0;
}
void insert(read_tasks::State& tasks,State& s,std::uint32_t generation,std::uint64_t key,std::uint64_t value,const Memory& m){
    auto* n=s.cache+hash(key);
    while(std::uint32_t(n->value)){
        if(!n->next){n->next=static_cast<CacheNode*>(m.allocate(m.user,sizeof(CacheNode)));n->next->value&=0xffffffff00000000ull;n->next->next=nullptr;}n=n->next;
    }
    n->value=value;n->address=key;n->generation=generation;n->split_generation=tasks.split.generation;
}
void prepare(read_tasks::State& tasks,State& s,const frame_reads::Reader& r){
    switch(tasks.split.requests){
    case 0:read(r,tasks.split.root,12,&s.list);break;
    case 1:
        s.page_count=std::min(s.remaining,static_cast<std::int32_t>((4096u-(s.page_address&4095u))>>3));
        read(r,s.page_address,std::uint32_t(s.page_count)<<3,s.page);break;
    case 2:{
        // Both original signed divisions are intentional. Zero divisors remain
        // invalid inputs rather than being hidden behind a fallback cadence.
        const auto divisor=signed32(std::uint32_t(5000000ll/s.interval)+1u);
        const auto chunk=std::max(2,s.unknown_count/divisor);
        s.unknown_end=std::min(s.unknown_count,signed32(std::uint32_t(s.unknown_index)+std::uint32_t(chunk)));
        for(auto i=s.unknown_index;i<s.unknown_end;++i){const auto index=s.unknown[i];read(r,s.entries[index]+12,4,s.identifiers+index);}break;
    }
    }
}
void consume(read_tasks::State& tasks,State& s,classification_tables::Tables& tables,const classification_tables::Catalog& catalog){
    switch(tasks.split.requests){
    case 0:
        if(!pointer(s.list.address)||std::uint32_t(s.list.count)-1u>99999u){tasks.split.available=0;break;}
        if(s.capacity<s.list.count){
            s.capacity=s.list.count*3/2+500;const auto bytes=std::size_t(std::int64_t(s.capacity))*16u;
            s.entries=static_cast<std::uint64_t*>(s.entries?catalog.memory.reallocate(catalog.memory.user,s.entries,bytes):catalog.memory.allocate(catalog.memory.user,bytes));
            s.identifiers=reinterpret_cast<std::uint32_t*>(s.entries+s.capacity);s.unknown=reinterpret_cast<std::int32_t*>(s.identifiers+s.capacity);
        }
        break;
    case 1:
        for(std::int32_t i=0;i<s.page_count;++i){const auto key=s.page[i];if(!pointer(key))continue;
            const auto index=signed32(tasks.split.index);++tasks.split.index;s.entries[index]=key;
            const auto value=lookup(tasks,s,tables.frame.cache.generation,key);
            if(!std::uint32_t(value))s.unknown[s.unknown_count++]=index;
            else if(std::uint8_t(value>>32)!=1)classification_tables::dispatch(tables,key,value,catalog);
        }
        break;
    case 2:
        for(auto i=s.unknown_index;i<s.unknown_end;++i){const auto index=s.unknown[i];const auto encoded=s.identifiers[index];if(!encoded)continue;
            const auto id=decode(encoded);const auto kind=object_catalog::lookup(catalog.state,id,catalog.remote,catalog.memory)->kind;if(!kind)continue;
            const auto key=s.entries[index];
            // Only identifier and kind are semantic. The original ABI copied
            // three uninitialized struct-padding bytes; source initializes them.
            const auto value=std::uint64_t(id)|(std::uint64_t(kind)<<32);
            insert(tasks,s,tables.frame.cache.generation,key,value,catalog.memory);
            if(kind!=1)classification_tables::dispatch(tables,key,value,catalog);
        }
        break;
    }
}
}
