#include "remaining_task_stages.hpp"
#include <algorithm>
#include <cstring>
#include <emmintrin.h>

namespace neptune::remaining_task_stages {
namespace {
using frame_reads::load;using frame_reads::store;
bool pointer(std::uint64_t value){return !(value&0xffff800000000007ull)&&(value&0x7fffffff0000ull);}
std::int32_t signed32(std::uint32_t value){std::int32_t out;std::memcpy(&out,&value,4);return out;}
std::int32_t add(std::uint32_t a,std::uint32_t b){return signed32(a+b);}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t size,void* destination){
    ++r.batch.count;memory::prepare_read(&r.batch.scatter,address,size,destination,nullptr,r.system);
}
std::uint32_t decode(std::uint32_t value){const auto x=value^0xf6a4e94cu;return ((x>>15)|(x<<17))^((x&0xffff8000u)<<1)^0xa7c3c78bu;}
bool transformed(std::uint64_t& value,const PointerTransform& t){
    if(!value)return false;
    value=t.available?t.apply(t.user,value):0;
    return pointer(value);
}
bool fallback(std::uint64_t& value,std::uint64_t previous,std::uint8_t& error,std::uint8_t code){
    if(pointer(value))return true;
    if(!previous){error=code;return false;}
    value=previous;return true;
}
bool transformed_fallback(std::uint64_t& value,std::uint64_t previous,std::uint8_t& error,std::uint8_t code,const PointerTransform& t){
    if(transformed(value,t))return true;
    if(!previous){error=code;return false;}
    value=previous;return true;
}
}

void prepare_primary(read_tasks::State& tasks,PrimaryState& s,const frame_reads::Reader& r){
    switch(tasks.primary_phase[0]){
    case 0:
        read(r,s.image_base()+0x140db0f8,8,&s.world);
        read(r,s.image_base()+0x142a67d0,8,&s.instance);
        read(r,s.image_base()+0x1409c270,8,&s.names);
        read(r,s.image_base()+0x1409c278,4,&s.name_count);break;
    case 1:
        read(r,s.world+12,4,&s.identifier);
        read(r,s.world+0x950,8,&s.object);
        read(r,s.world+0xc8,8,&s.root);break;
    case 2:
        read(r,s.instance+0x38,8,&s.level);
        read(r,s.root+0x248,8,&s.list);break;
    case 3:
        read(r,s.level+0x654,8,s.scalars.data());
        read(r,s.level+0x4d8,8,&s.camera);
        read(r,s.level+0x4d0,8,&s.entity);
        read(r,s.level+0x550,8,&s.controls);break;
    }
}
void consume_primary(read_tasks::State& tasks,PrimaryState& s,frame_reads::State& frame,
                     const classification_tables::Catalog& c,const PointerTransform& t){
    auto& error=tasks.primary_phase[1];
    switch(tasks.primary_phase[0]){
    case 0:
        if(!transformed_fallback(s.world,frame.world.object,error,1,t))return;
        if(!fallback(s.instance,s.previous_instance,error,2))return;
        if(transformed(s.names,t)&&s.name_count<=0x400000u)return;
        if(!s.previous_names){error=3;return;}
        s.names=s.previous_names;s.name_count=s.previous_name_count;break;
    case 1:{
        bool classified=false;
        if(s.identifier){
            s.identifier=decode(s.identifier);
            s.classification=object_catalog::lookup(c.state,s.identifier,c.remote,c.memory);
            classified=s.classification->kind==6;
        }
        if(!classified){
            if(!s.previous_identifier){error=5;return;}
            s.identifier=s.previous_identifier;
            s.classification=object_catalog::lookup(c.state,s.identifier,c.remote,c.memory);
            if(s.classification->kind!=6){error=4;return;}
        }
        if(!transformed_fallback(s.object,tasks.object.object,error,6,t))return;
        (void)transformed_fallback(s.root,s.previous_root,error,7,t);break;
    }
    case 2:
        if(!transformed_fallback(s.level,frame.detail.object,error,8,t))return;
        (void)transformed_fallback(s.list,tasks.split.root,error,9,t);break;
    case 3:
        // Original COMISS branches leave unordered values unchanged.
        if(s.scalars[0]<0.1f||s.scalars[0]>10.f)s.scalars[0]=s.previous_scalars[0];
        if(s.scalars[1]<-10.f||s.scalars[1]>-0.1f)s.scalars[1]=s.previous_scalars[1];
        if(!fallback(s.camera,frame.camera.object,error,10))return;
        if(!fallback(s.entity,tasks.entity.root,error,11))return;
        (void)fallback(s.controls,tasks.controls_root,error,12);break;
    }
}

void prepare_spatial(spatial_tasks::State& tasks,SpatialState& s,const frame_reads::Reader& r){
    if(!tasks.active)return;
    switch(tasks.phase){
    case 0:
        s.end=std::min(tasks.due_count,add(tasks.index,tasks.batch_size));
        for(auto i=signed32(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];const auto address=load<std::uint64_t>(n,0);
            read(r,address+0x4a0,8,n.bytes.data()+0x18);
            read(r,address+0x480,8,n.bytes.data()+0x30);
        }break;
    case 1:
        for(auto i=signed32(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];
            if(load<std::uint64_t>(n,0))read(r,load<std::uint64_t>(n,0x18)+0x220,12,n.bytes.data()+0x20);
        }break;
    }
}
void consume_spatial(spatial_tasks::State& tasks,SpatialState& s,frame_reads::State& frame,const PointerTransform& t){
    if(!tasks.active)return;
    switch(tasks.phase){
    case 0:{
        bool none=true;
        for(auto i=signed32(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];
            if(!pointer(load<std::uint64_t>(n,0x18))||!load<std::uint64_t>(n,0x30)){store<std::uint64_t>(n,0,0);continue;}
            auto value=load<std::uint64_t>(n,0x30);const bool valid=transformed(value,t);store(n,0x30,value);
            if(!valid){store<std::uint64_t>(n,0,0);continue;}none=false;
        }
        if(none)tasks.phase=1;
        break;
    }
    case 1:
        for(auto i=signed32(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];if(!load<std::uint64_t>(n,0))continue;
            const auto values=_mm_setr_ps(load<float>(n,0x20),load<float>(n,0x24),load<float>(n,0x28),0.f);
            const auto abs=_mm_and_ps(values,_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff)));
            if((_mm_movemask_ps(_mm_cmplt_ps(abs,_mm_set1_ps(1000000000.f)))&7)!=7||!(_mm_movemask_ps(_mm_cmpgt_ps(abs,_mm_setzero_ps()))&7)){
                store<std::uint64_t>(n,0,0);continue;
            }
            constexpr std::uint64_t prime=0x100000001b3ull;
            const auto signature=((load<std::uint64_t>(n,0x18)*prime^load<std::uint64_t>(n,0x30))*prime^load<std::uint64_t>(n,0x20))*prime^load<std::uint32_t>(n,0x28);
            const auto offsets=_mm_cvtepi32_ps(_mm_setr_epi32(signed32(frame.world.index_a),signed32(frame.world.index_b),0,0));
            alignas(16) float out[4];_mm_store_ps(out,_mm_add_ps(values,offsets));std::memcpy(n.bytes.data()+0x20,out,8);
            store(n,0xe,std::uint8_t(load<std::uint8_t>(n,0xc)&&signature==load<std::uint64_t>(n,0x38)));
            store(n,0x38,signature);store<std::uint8_t>(n,0xc,1);store(n,0x10,frame.time.milliseconds);
        }break;
    }
}
}
