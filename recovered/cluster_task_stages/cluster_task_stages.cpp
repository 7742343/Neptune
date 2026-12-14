#include "cluster_task_stages.hpp"
#include <algorithm>
#include <cstring>
#include <emmintrin.h>
namespace neptune::cluster_task_stages {
namespace {
using frame_reads::load;using frame_reads::store;
std::int32_t si(std::uint32_t v){std::int32_t r;std::memcpy(&r,&v,4);return r;}
std::int32_t add(std::int32_t a,std::int32_t b){return si(std::uint32_t(a)+std::uint32_t(b));}
bool pointer(std::uint64_t v){return !(v&0xffff800000000007ull)&&(v&0x7fffffff0000ull);}
bool item(std::uint64_t v,std::int32_t capacity){return pointer(v)&&(si(std::uint32_t(v>>32))<-1||si(std::uint32_t(v>>32))>=capacity||si(std::uint32_t(v))<-1||si(std::uint32_t(v))>=capacity);}
std::uint32_t decode(std::uint32_t value){const auto x=value^0xf6a4e94cu;return ((x>>15)|(x<<17))^((x&0xffff8000u)<<1)^0xa7c3c78bu;}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t size,void* out){++r.batch.count;memory::prepare_read(&r.batch.scatter,address,size,out,nullptr,r.system);}
void empty(Node& n,std::int64_t time){
    const auto previous=load<std::uint64_t>(n,0x20);store<std::uint32_t>(n,0xb8,0);store<std::uint8_t>(n,0xc,1);store(n,0x18,time);store<std::uint8_t>(n,0xe,0);
    store<std::uint64_t>(n,0x38,0);store<std::uint64_t>(n,0x40,0);if(previous!=2)store<std::uint64_t>(n,0x20,2);store(n,0xf,std::uint8_t(previous==2));
}
std::size_t aligned(std::size_t n){return (n+7u)&~std::size_t(7u);}
void grow(Node& n,std::int32_t count,const Memory& m){
    const auto old=load<std::int32_t>(n,0xbc);if(old>=count)return;
    const auto number=std::size_t(std::int64_t(count));const auto history=aligned(number*13u);const auto destinations=aligned(history+number*14u);const auto tail=number-1u;
    const auto bytes=destinations+tail*28u;std::uint8_t* base;
    if(!old)base=static_cast<std::uint8_t*>(m.allocate(m.user,bytes));
    else{
        base=static_cast<std::uint8_t*>(m.reallocate(m.user,load<void*>(n,0x50),bytes));
        // The original CRT copy supports overlapping growth of this block.
        std::memmove(base+history,base+aligned(std::size_t(std::int64_t(old))*13u),std::size_t(std::int64_t(old))*14u);
    }
    store(n,0x50,base);store(n,0xbc,count);store(n,0x58,base+number*8u);store(n,0x60,base+number*12u);
    store(n,0x68,base+destinations);store(n,0x70,base+destinations+tail*8u);store(n,0x78,base+destinations+tail*16u);
    store(n,0x98,base+history);store(n,0xa0,base+history+number*8u);store(n,0xa8,base+history+number*12u);store(n,0xb0,base+history+number*13u);
    const auto previous=std::size_t(std::int64_t(old));std::memset(base+history+number*8u+previous*4u,0,(number-previous)*4u);std::memset(base+history+number*13u+previous,0,number-previous);
}
std::uint8_t kind(const classification_tables::Catalog& c,std::uint32_t id){return object_catalog::lookup(c.state,id,c.remote,c.memory)->kind;}
}
void prepare(cluster_tasks::State& tasks,State& s,const frame_reads::Reader& r){
    switch(tasks.phase){
    case 0:
        s.end=std::min(tasks.due_count,add(si(tasks.index),si(tasks.batch_size)));
        for(auto i=si(tasks.index);i<s.end;++i){auto* n=tasks.due[i];read(r,load<std::uint64_t>(*n,0)+0x268,16,n->bytes.data()+0x28);}break;
    case 1:
        for(auto i=si(tasks.index);i<s.end;++i){auto* n=tasks.due[i];if(!load<std::uint8_t>(*n,0xe))continue;const auto number=load<std::int32_t>(*n,0x30);auto address=load<std::uint64_t>(*n,0x28);
            for(std::int32_t j=0;j<number;++j,address+=16)read(r,address,8,load<std::uint64_t*>(*n,0x50)+j);
        }break;
    case 2:
        for(auto i=si(tasks.index);i<s.end;++i){auto* n=tasks.due[i];if(load<std::uint8_t>(*n,0xe)){const auto address=*load<std::uint64_t*>(*n,0x50);if(address)read(r,address+12,4,load<void*>(*n,0x58));}}break;
    case 3:
        s.classification_end=std::min(s.classification_count,add(si(tasks.tertiary_index),s.classification_batch));
        for(auto i=si(tasks.tertiary_index);i<s.classification_end;++i){auto& entry=s.classifications[i];read(r,entry.address+12,4,entry.identifier);}break;
    case 4:
        s.result_end=std::min(si(tasks.secondary_index),add(s.index,s.batch));
        for(auto i=s.index;i<s.result_end;++i){read(r,s.addresses[i]+0x898,8,s.references[i]);read(r,s.addresses[i]+0x220,12,s.positions[i]);}break;
    }
}
void consume(cluster_tasks::State& tasks,State& s,frame_reads::State& frame,const classification_tables::Catalog& c){
    switch(tasks.phase){
    case 0:
        s.no_lists=1;
        for(auto i=si(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];const auto address=load<std::uint64_t>(n,0x28);const auto number=load<std::int32_t>(n,0x30);
            if(!pointer(address)||number<1||number>1000||load<std::int32_t>(n,0x34)<number){store<std::uint64_t>(n,0,0);store<std::uint8_t>(n,0xe,0);continue;}
            if(!load<std::uint8_t>(n,0x10)){
                if(address==load<std::uint64_t>(n,0x38)&&number==load<std::int32_t>(n,0x40)){store<std::uint8_t>(n,0xe,1);s.no_lists=0;continue;}
                store<std::uint8_t>(n,0xf,0);
            }
            store<std::uint8_t>(n,0x10,1);store<std::uint32_t>(n,0x48,0);
            if(number==1){empty(n,frame.time.milliseconds);continue;}
            store<std::uint8_t>(n,0xe,1);s.no_lists=0;grow(n,number,c.memory);
        }
        break;
    case 1:{
        s.no_items=1;bool first_needed=false;
        for(auto i=si(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];if(!load<std::uint8_t>(n,0xe))continue;
            auto* entries=load<std::uint64_t*>(n,0x50);auto* identifiers=load<std::uint32_t*>(n,0x58);auto* kinds=load<std::uint8_t*>(n,0x60);
            auto* history=load<std::uint64_t*>(n,0x98);auto* old_ids=load<std::uint32_t*>(n,0xa0);auto* old_kinds=load<std::uint8_t*>(n,0xa8);auto* valid=load<std::uint8_t*>(n,0xb0);
            const auto number=load<std::int32_t>(n,0x30),capacity=load<std::int32_t>(n,0x34);
            if(!load<std::uint8_t>(n,0x10)){
                bool unchanged=item(entries[0],capacity)&&entries[0]==load<std::uint64_t>(n,0x88);
                if(unchanged)for(std::int32_t j=1;j<number;++j){if(valid[j]?entries[j]!=history[j]:item(entries[j],capacity)){unchanged=false;break;}}
                if(unchanged){store(n,0x18,frame.time.milliseconds);store<std::uint8_t>(n,0xe,0);continue;}
                store<std::uint8_t>(n,0xf,0);store<std::uint32_t>(n,0x48,0);
            }
            if(!item(entries[0],capacity)){empty(n,frame.time.milliseconds);continue;}
            if(!load<std::uint8_t>(n,0x80))first_needed=true;
            else if(entries[0]!=load<std::uint64_t>(n,0x88)){store<std::uint8_t>(n,0x80,0);first_needed=true;}
            else{identifiers[0]=load<std::uint32_t>(n,0x90);kinds[0]=load<std::uint8_t>(n,0x94);entries[0]=0;}
            s.no_items=0;const auto old_count=load<std::int32_t>(n,0x40);const auto delta=add(old_count,-number);
            for(std::int32_t j=1;j<number;++j){const auto value=entries[j];
                if(!item(value,capacity)){entries[j]=0;valid[j]=0;kinds[j]=0;continue;}
                if(old_count==number){if(valid[j]&&history[j]==value){identifiers[j]=old_ids[j];kinds[j]=old_kinds[j];entries[j]=0;}continue;}
                std::int32_t found=-1;
                if(valid[j]&&history[j]==value)found=j;
                else if(delta>0&&j-delta>=1&&j-delta<old_count&&valid[j-delta]&&history[j-delta]==value)found=j-delta;
                else for(std::int32_t k=1;k<old_count;++k)if(valid[k]&&history[k]==value){found=k;break;}
                if(found<0)valid[j]=0;
                else{identifiers[j]=old_ids[found];kinds[j]=old_kinds[found];valid[j]=valid[found];}
            }
            if(old_count!=number){
                for(std::int32_t j=1;j<number;++j)if(entries[j]&&valid[j]){history[j]=entries[j];old_ids[j]=identifiers[j];old_kinds[j]=kinds[j];entries[j]=0;}
                for(auto j=number;j<load<std::int32_t>(n,0xbc);++j)valid[j]=0;
            }
        }
        s.no_first_identifiers=std::uint8_t(!first_needed);break;
    }
    case 2:
        for(auto i=si(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];if(!load<std::uint8_t>(n,0xe))continue;const auto first=*load<std::uint64_t*>(n,0x50);if(!first)continue;
            const auto encoded=*load<std::uint32_t*>(n,0x58);const auto id=encoded?decode(encoded):0;
            if(id&&kind(c,id)==2){
                if(first==load<std::uint64_t>(n,0x88)&&id==load<std::uint32_t>(n,0x90))store<std::uint8_t>(n,0x80,1);
                else{store<std::uint8_t>(n,0x80,0);store(n,0x88,first);store(n,0x90,id);store<std::uint8_t>(n,0x94,2);}
            }else empty(n,frame.time.milliseconds);
        }break;
    case 3:
        for(auto i=si(tasks.tertiary_index);i<s.classification_end;++i){auto& entry=s.classifications[i];if(*entry.identifier)*entry.identifier=decode(*entry.identifier);*entry.kind=*entry.identifier?kind(c,*entry.identifier):0;}break;
    case 4:
        for(auto i=s.index;i<s.result_end;++i){auto* reference=s.references[i];if(!pointer(*reference)){*reference=0;continue;}auto* xyz=s.positions[i];
            const auto values=_mm_setr_ps(xyz[0],xyz[1],xyz[2],0.f);const auto abs=_mm_and_ps(values,_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff)));
            if((_mm_movemask_ps(_mm_cmplt_ps(abs,_mm_set1_ps(1000000000.f)))&7)!=7||!(_mm_movemask_ps(_mm_cmpgt_ps(abs,_mm_setzero_ps()))&7)){*reference=0;continue;}
            const auto x=_mm_cvtepi32_ps(_mm_cvtsi32_si128(si(frame.world.index_a)));
            const auto y=_mm_cvtepi32_ps(_mm_cvtsi32_si128(si(frame.world.index_b)));
            _mm_store_ss(xyz,_mm_add_ss(x,_mm_load_ss(xyz)));
            _mm_store_ss(xyz+1,_mm_add_ss(y,_mm_load_ss(xyz+1)));
            // 4B6FA copies Z without arithmetic: preserve negative zero and
            // denormal bits instead of adding a zero third vector lane.
            _mm_store_ss(xyz+2,_mm_movehl_ps(values,values));
        }break;
    }
}
}
