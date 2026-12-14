#include "basic_task_stages.hpp"
#include <algorithm>
#include <cstring>
namespace neptune::basic_task_stages {
namespace {
bool pointer(std::uint64_t v){return !(v&0xffff800000000007ull)&&(v&0x7fffffff0000ull);}
std::int32_t signed32(std::uint32_t v){std::int32_t s;std::memcpy(&s,&v,4);return s;}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t bytes,void* out){++r.batch.count;memory::prepare_read(&r.batch.scatter,address,bytes,out,nullptr,r.system);}
#include "message.inc"
}
const char16_t* excess_worlds_message(){return excess_worlds_text;}
void prepare_world(read_tasks::State& tasks,State& s,const frame_reads::Reader& r){
    auto& w=s.world;
    switch(tasks.world_phase[0]){
    case 0:read(r,w.image_base()+0x139f3148,8,&w.object);break;
    case 1:read(r,w.object+8,16,&w.list);break;
    case 2:read(r,w.list.address,std::uint32_t(w.list.count)<<3,w.output.data());break;
    }
}
void consume_world(read_tasks::State& tasks,State& s,const Notice& notice){
    auto& w=s.world;
    switch(tasks.world_phase[0]){
    case 0:
        if(!pointer(w.object)){if(tasks.world.object)w.object=tasks.world.object;else tasks.world_phase[1]=1;}
        break;
    case 1:
        if(pointer(w.list.address)&&w.list.count>0&&w.list.count<=w.list.capacity&&w.list.count<=100){
            if(w.list.count>2){if(w.diagnostic)notice.publish(notice.user,excess_worlds_text,w.list.count);w.list.count=2;}
        }else{
            std::uint64_t fallback;std::memcpy(&fallback,tasks.world.values.data(),8);
            if(fallback)std::memcpy(&w.list,tasks.world.values.data(),16);else tasks.world_phase[1]=2;
        }
        break;
    case 2:
        w.count=0;
        for(std::int32_t i=0;i<w.list.count;++i){const auto value=w.output[static_cast<std::size_t>(i)];if(pointer(value))w.output[static_cast<std::size_t>(w.count++)]=value;}
        if(!w.count){
            if(tasks.world.count){std::memcpy(w.output.data(),w.backup.data(),std::size_t(std::int64_t(signed32(tasks.world.count)))*8);w.count=signed32(tasks.world.count);}
            else tasks.world_phase[1]=3;
        }
        break;
    }
}
void prepare_controls(read_tasks::State& tasks,State& s,const frame_reads::Reader& r){
    auto& c=s.controls;
    if(tasks.controls_phase[0]==0)read(r,tasks.controls_root+0x138,12,&c.list);
    else if(tasks.controls_phase[0]==1)for(std::int32_t i=0;i<c.list.count;++i)read(r,c.list.address+std::uint64_t(std::int64_t(i))*40u,4,c.identifiers+i);
}
void consume_controls(read_tasks::State& tasks,State& s,const Catalog& catalog){
    auto& c=s.controls;
    if(tasks.controls_phase[0]==0){
        if(!pointer(c.list.address)||std::uint32_t(c.list.count)-2u>998u){tasks.controls_phase[1]=1;return;}
        if(c.capacity<c.list.count){
            c.capacity=c.list.count;const auto bytes=std::size_t(std::int64_t(c.list.count))*4;
            c.identifiers=static_cast<std::uint32_t*>(c.identifiers?catalog.memory.reallocate(catalog.memory.user,c.identifiers,bytes):catalog.memory.allocate(catalog.memory.user,bytes));
        }
    }else if(tasks.controls_phase[0]==1){
        c.first=0;c.second=0;
        for(std::int32_t i=0;i<c.list.count;++i){
            const auto kind=object_catalog::lookup(catalog.state,c.identifiers[i],catalog.remote,catalog.memory)->kind;
            if(kind==0x28)c.first=c.list.address+std::uint64_t(std::int64_t(i))*40u+16u;
            else if(kind==0x29)c.second=c.list.address+std::uint64_t(std::int64_t(i))*40u+16u;
            if(c.first&&c.second)break;
        }
    }
}
void prepare_reference(reference_tasks::State& refs,State& s,const frame_reads::Reader& r){
    if(!refs.active)return;
    if(refs.phase==0){
        s.reference_end=static_cast<std::uint32_t>(std::min(refs.due_count,signed32(refs.index+refs.batch_size)));
        for(auto i=signed32(refs.index);i<signed32(s.reference_end);++i){auto* n=refs.due[i];read(r,n->address+0xb0,8,&n->retained);}
    }else if(refs.phase==1){
        for(auto i=signed32(refs.index);i<signed32(s.reference_end);++i){auto* n=refs.due[i];if(n->address)read(r,n->retained+0x270,4,&n->result);}
    }
}
void consume_reference(reference_tasks::State& refs,State& s,const Catalog& catalog){
    if(!refs.active)return;
    if(refs.phase==0){
        bool none=true;
        for(auto i=signed32(refs.index);i<signed32(s.reference_end);++i){auto* n=refs.due[i];if(pointer(n->retained))none=false;else n->address=0;}
        if(none)refs.phase=1;
    }else if(refs.phase==1){
        for(auto i=signed32(refs.index);i<signed32(s.reference_end);++i){auto* n=refs.due[i];if(!n->address)continue;
            if(!n->result||!object_catalog::lookup(catalog.state,n->result,catalog.remote,catalog.memory)->kind)n->address=0;
        }
    }
}
}
