#include "entity_task_stages.hpp"
namespace neptune::entity_task_stages {
namespace {
bool pointer(std::uint64_t v){return !(v&0xffff800000000007ull)&&(v&0x7fffffff0000ull);}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t bytes,void* out){++r.batch.count;memory::prepare_read(&r.batch.scatter,address,bytes,out,nullptr,r.system);}
std::uint32_t decode(std::uint32_t value){const auto x=value^0xf6a4e94cu;return ((x>>15)|(x<<17))^((x&0xffff8000u)<<1)^0xa7c3c78bu;}
}
std::uint8_t cached_kind(State& s,std::uint32_t generation,std::uint64_t address){
    const auto hash=(((address>>3)*0x397f4a7c15ull)>>32)&127u;
    for(auto* p=s.cache+hash;p;p=p->next){
        if(p->address!=address||p->seen<generation-1u)continue;
        if(!p->valid||p->classified+5u<generation)return 0xff;
        p->seen=generation;return p->kind;
    }
    return 0xff;
}
void prepare(read_tasks::State& tasks,State& s,const frame_reads::Reader& r){
    switch(tasks.entity.phase[0]){
    case 0:read(r,tasks.entity.root+0x558,12,&s.list);break;
    case 1:
        for(std::int32_t i=0;i<s.list.count;++i)read(r,s.list.address+0x58u+std::uint64_t(std::int64_t(i))*0x88u,8,s.entries+i);
        break;
    case 2:{
        auto i=s.index;s.requests=0;
        while(i<s.list.count&&s.requests<2){const auto value=s.entries[i];if(value&&s.kinds[i]==0xff){read(r,value+12,4,s.identifiers.data()+s.requests);s.pending[s.requests]=value;++s.requests;}++i;}
        s.index=i;break;
    }
    case 3:
        if(s.mask&1)read(r,s.first+0x4c0,8,&s.first_level);
        if(s.mask&2)read(r,s.second+0x478,8,&s.second_result);
        break;
    case 4:if(s.mask&1)read(r,s.first_level+0x38,8,&s.first_result);break;
    }
}
void consume(read_tasks::State& tasks,State& s,const Memory& memory){
    switch(tasks.entity.phase[0]){
    case 0:
        if(!pointer(s.list.address)||std::uint32_t(s.list.count)-1u>999u){tasks.entity.phase[1]=1;break;}
        if(s.capacity<s.list.count){
            s.capacity=s.list.count;const auto size=std::size_t(std::int64_t(s.list.count))*9u;
            s.entries=static_cast<std::uint64_t*>(s.entries?memory.reallocate(memory.user,s.entries,size):memory.allocate(memory.user,size));
            s.kinds=reinterpret_cast<std::uint8_t*>(s.entries+s.capacity);
        }
        break;
    case 1:{
        s.mask=0;s.unknown=0;bool any=false;
        for(std::int32_t i=0;i<s.list.count;++i){const auto value=s.entries[i];if(!pointer(value)){s.entries[i]=0;continue;}
            any=true;const auto kind=cached_kind(s,tasks.entity.generation,value);s.kinds[i]=kind;
            if(kind==0xff)s.unknown=1;
            else if(kind==7){s.mask|=1;s.first=value;}
            else if(kind==8){s.mask|=2;s.second=value;}
        }
        if(!any)tasks.entity.phase[1]=2;
        break;
    }
    case 2:for(unsigned i=0;i<s.requests;++i)if(s.identifiers[i])s.identifiers[i]=decode(s.identifiers[i]);break;
    case 3:
        if((s.mask&1)&&!pointer(s.first_level))s.mask&=0xfe;
        if((s.mask&2)&&!pointer(s.second_result))s.mask&=0xfd;
        break;
    case 4:if(!pointer(s.first_result))s.mask&=0xfe;break;
    }
}
}
