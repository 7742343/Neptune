#include "reference_tasks.hpp"
#include <algorithm>
#include <cstring>
namespace neptune::reference_tasks {
namespace {
std::int32_t signed32(std::uint32_t u){std::int32_t v;std::memcpy(&v,&u,4);return v;}
}
void prepare(State& s,const Memory& memory){
    s.expired=0;std::uint32_t total=0;
    for(unsigned i=0;i<2048;++i)for(auto* n=s.buckets+i;n;n=n->next){
        if(!n->address)continue;
        if(n->generation!=*n->reference){n->address=0;++s.expired;continue;}
        n->scheduled=n->result==0;total+=n->scheduled;
    }
    s.due_count=signed32(total);if(!total)return;
    if(s.capacity<s.due_count){
        const auto capacity=signed32(total*2u+500u);const auto bytes=static_cast<std::size_t>(std::int64_t(capacity))*8u;
        s.due=static_cast<Node**>(s.due?memory.reallocate(memory.user,s.due,bytes):memory.allocate(memory.user,bytes));s.capacity=capacity;
    }
    std::size_t at=0;
    for(unsigned i=0;i<2048;++i)for(auto* n=s.buckets+i;n;n=n->next)if(n->address&&n->scheduled)s.due[at++]=n;
}
void count(State& s){
    s.alive=0;auto* bucket=s.buckets;
    for(unsigned i=0;i<2048;++i,++bucket)for(auto* n=bucket;n;n=n->next)if(n->address)++s.alive;
}
std::uint8_t begin(State& s,std::uint32_t generation,const Memory& memory){
    if(s.generation_snapshot==generation){s.active=0;return 0;}
    s.generation_snapshot=generation;prepare(s,memory);const auto active=std::uint8_t(s.due_count!=0);s.active=active;
    if(s.due_count){s.phase=0;s.index=0;s.batch_size=static_cast<std::uint32_t>(std::max(2,s.due_count/30));}
    else if(s.expired)count(s);
    return active;
}
void insert(State& s,std::uint64_t address,const std::uint32_t* reference,const Memory& memory){
    const auto hash=((address>>3)*0x1b97f4a7c15ull)>>32;
    auto* bucket=s.buckets+(hash&0x7ff);
    // Search the entire chain before reusing any empty slot. An existing entry
    // keeps its original generation-reference pointer, not the new argument.
    for(auto* n=bucket;n;n=n->next)if(n->address==address){
        if(n->generation+1u!=*n->reference)n->result=0;
        n->generation=*n->reference;return;
    }
    auto* n=bucket;
    while(n->address){
        if(!n->next){n->next=static_cast<Node*>(memory.allocate(memory.user,sizeof(Node)));n->next->address=0;n->next->next=nullptr;}
        n=n->next;
    }
    n->address=address;n->result=0;n->generation=*reference;n->reference=reference;
}
}
