#include "primary_object_stages.hpp"
#include "rotation_math.hpp"
#include <algorithm>
#include <cstring>
#include <emmintrin.h>
namespace neptune::remaining_task_stages {
namespace {
using frame_reads::load;using frame_reads::store;
bool pointer(std::uint64_t value){return !(value&0xffff800000000007ull)&&(value&0x7fffffff0000ull);}
std::int32_t signed32(std::uint32_t value){std::int32_t out;std::memcpy(&out,&value,4);return out;}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t size,void* destination){
    ++r.batch.count;memory::prepare_read(&r.batch.scatter,address,size,destination,nullptr,r.system);
}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
bool finite_position(const frame_reads::Primary& n){
    const auto v=_mm_setr_ps(load<float>(n,0x28),load<float>(n,0x2c),load<float>(n,0x30),0.f);
    const auto a=_mm_and_ps(v,_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff)));
    return (_mm_movemask_ps(_mm_cmplt_ps(a,_mm_set1_ps(1000000000.f)))&7)==7;
}
bool finite_rotation(const frame_reads::Primary& n){
    const auto v=_mm_loadu_ps(reinterpret_cast<const float*>(n.bytes.data()+0x48));
    const auto a=_mm_and_ps(v,_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff)));
    return (_mm_movemask_ps(_mm_cmplt_ps(a,_mm_set1_ps(1000000000.f)))&15)==15;
}
}
void prepare_primary_objects(read_task_tables::Primary& tasks,PrimaryObjectState& s,const frame_reads::Reader& r){
    if(!tasks.active)return;
    switch(tasks.phase){
    case 0:
        s.end=std::min(tasks.due_count,signed32(tasks.index+tasks.batch_size));
        for(auto i=signed32(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];
            read(r,load<std::uint64_t>(n,0)+0x150,8,n.bytes.data()+0x88);
            if(load<std::uint8_t>(n,0x14)==37&&!load<std::uint8_t>(n,0x1a)&&load<std::uint8_t>(n,0x1c)){
                if(!load<std::uint8_t>(n,0x16))store(n,0x24,load<std::uint32_t>(n,0x20));
                read(r,load<std::uint64_t>(n,0)+0x834,4,n.bytes.data()+0x20);
            }
        }break;
    case 1:
        for(auto i=signed32(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];if(!load<std::uint8_t>(n,0x18))continue;
            if(!load<std::uint8_t>(n,0x19)){
                if(!load<std::uint8_t>(n,0x16))std::memcpy(n.bytes.data()+0x34,n.bytes.data()+0x28,12);
                read(r,load<std::uint64_t>(n,0x90)+0x220,12,n.bytes.data()+0x28);
            }
            if(load<std::uint8_t>(n,0x14)==36)read(r,load<std::uint64_t>(n,0x90)+0x210,16,n.bytes.data()+0x48);
        }break;
    }
}
void consume_primary_objects(read_task_tables::Primary& tasks,PrimaryObjectState& s,frame_reads::State& frame,const PointerTransform& t){
    if(!tasks.active)return;
    switch(tasks.phase){
    case 0:{
        bool none=true;
        for(auto i=signed32(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];auto address=load<std::uint64_t>(n,0x88);
            if(address)address=t.available?t.apply(t.user,address):0;
            if(!pointer(address)){store<std::uint64_t>(n,0,0);store<std::uint8_t>(n,0x18,0);continue;}
            store(n,0x88,address);store(n,0x90,address);
            const auto next=std::uint8_t(!load<std::uint8_t>(n,0x19)||load<std::uint8_t>(n,0x14)==36);store(n,0x18,next);
            if(next)none=false;
            else{store<std::uint16_t>(n,0x15,1);store(n,0x68,frame.time.milliseconds);}
            if(load<std::uint8_t>(n,0x14)==37&&!load<std::uint8_t>(n,0x1a)&&load<std::uint8_t>(n,0x1c)&&!load<std::uint8_t>(n,0x16)&&load<float>(n,0x24)!=load<float>(n,0x20)){
                store(n,0x24,load<std::uint32_t>(n,0x20));store<std::uint8_t>(n,0x1a,1);store(n,0x80,frame.time.milliseconds);
            }
        }
        if(none)tasks.phase=1;
        break;
    }
    case 1:
        for(auto i=signed32(tasks.index);i<s.end;++i){auto& n=*tasks.due[i];if(!load<std::uint8_t>(n,0x18))continue;
            const auto moved=load<std::uint8_t>(n,0x19),kind=load<std::uint8_t>(n,0x14);
            if((!moved&&!finite_position(n))||(kind==36&&!finite_rotation(n))){store<std::uint64_t>(n,0,0);continue;}
            if(!moved){
                const auto offsets=_mm_cvtepi32_ps(_mm_setr_epi32(signed32(frame.world.index_a),signed32(frame.world.index_b),0,0));
                const auto xy=_mm_setr_ps(load<float>(n,0x28),load<float>(n,0x2c),0.f,0.f);alignas(16) float adjusted[4];_mm_store_ps(adjusted,_mm_add_ps(offsets,xy));
                std::memcpy(n.bytes.data()+0x28,adjusted,8);
                if(!load<std::uint8_t>(n,0x16)){
                    const auto dx=sub(adjusted[0],load<float>(n,0x34)),dy=sub(adjusted[1],load<float>(n,0x38)),dz=sub(load<float>(n,0x30),load<float>(n,0x3c));
                    const auto distance=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(add(add(mul(dy,dy),mul(dx,dx)),mul(dz,dz)))));
                    if(distance>30.f){std::memcpy(n.bytes.data()+0x34,n.bytes.data()+0x28,12);store<std::uint8_t>(n,0x19,1);store(n,0x78,frame.time.milliseconds);}
                }
            }
            if(kind==36){float q[4],euler[3];std::memcpy(q,n.bytes.data()+0x48,16);rotation_math::quaternion_to_euler(q,euler);std::memcpy(n.bytes.data()+0x58,euler,12);}
            store<std::uint16_t>(n,0x15,1);store(n,0x68,frame.time.milliseconds);
        }break;
    }
}
}
