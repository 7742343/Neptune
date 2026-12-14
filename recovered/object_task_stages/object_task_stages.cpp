#include "object_task_stages.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace neptune::object_task_stages {
namespace {
bool pointer(std::uint64_t v){return !(v&0xffff800000000007ull)&&(v&0x7fffffff0000ull);}
std::int32_t signed32(std::uint32_t v){std::int32_t r;std::memcpy(&r,&v,4);return r;}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t size,void* out,std::uint32_t* done=nullptr){++r.batch.count;memory::prepare_read(&r.batch.scatter,address,size,out,done,r.system);}
void values_failed(read_tasks::ObjectTask& o){if(o.valid<3&&++o.valid==3){o.pending=0;o.count=0;}}
void auxiliary_failed(read_tasks::ObjectTask& o){if(o.read_stage<3&&++o.read_stage==3)o.data_valid=0;}
}
bool valid_circle(const Circle& c,BoundsView b){
    const auto mask=_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff));
    const auto xy=_mm_setr_ps(c.center[0],c.center[1],0,0);
    if((_mm_movemask_ps(_mm_cmplt_ps(_mm_and_ps(xy,mask),_mm_set1_ps(1000000000.f)))&3)!=3)return false;
    if(!(c.radius<1000000000.f&&c.radius>-1000000000.f))return false;
    if(c.center[0]<0.f||c.center[1]<0.f)return false;
    const auto size=_mm_cvtsi64_ss(_mm_setzero_ps(),static_cast<std::int64_t>(b.extent()));
    const auto limit=_mm_cvtss_f32(size);
    if(limit<c.center[0]||limit<c.center[1]||c.radius<0.f)return false;
    return !(_mm_cvtss_f32(_mm_mul_ss(size,_mm_set_ss(0.8880000114440918f)))<c.radius);
}
void prepare(read_tasks::State& tasks,StateView s,const frame_reads::Reader& r){
    auto& o=tasks.object;
    switch(o.completed){
    case 0:
        read(r,o.object+0x540,4,&s.value);
        if(o.snapshot[1])read(r,o.object+0xd10,12,&s.circles);
        read(r,o.object+0xba0,12,&s.values);
        if(o.active_mode)read(r,o.address_b+0x4a8,8,&s.auxiliary);
        break;
    case 1:
        if(o.snapshot[1])read(r,s.circles.address+std::uint64_t(std::int64_t(signed32(std::uint32_t(s.circles.count)-2u)))*8u,8,&s.circle);
        if(s.values.count)read(r,s.values.address,std::uint32_t(s.values.count)<<2,s.received.data(),&s.bytes);
        if(o.active_mode)read(r,s.auxiliary+0x2c8,16,s.auxiliary_values.data(),&s.auxiliary_bytes);
        break;
    case 2:
        read(r,s.circle+0xc0,8,s.outer.center.data());read(r,s.circle+0xcc,4,&s.outer.radius);
        read(r,s.circle+0xb0,8,s.inner.center.data());read(r,s.circle+0xbc,4,&s.inner.radius);
        break;
    }
}
void consume(read_tasks::State& tasks,StateView s){
    auto& o=tasks.object;
    switch(o.completed){
    case 0:
        if(s.value>200)s.value=0;
        if(o.snapshot[1]&&(!pointer(s.circles.address)||std::uint32_t(s.circles.count)-2u>998u))o.snapshot[1]=0;
        if(!pointer(s.values.address)||s.values.count<1||s.values.count>256){s.values.count=0;values_failed(o);}
        if(o.active_mode&&!pointer(s.auxiliary)){o.active_mode=0;auxiliary_failed(o);}
        break;
    case 1:
        if(o.snapshot[1]&&!pointer(s.circle))o.snapshot[1]=0;
        if(s.values.count){
            const auto bytes=std::uint64_t(std::int64_t(s.values.count))*4u;
            bool good=s.bytes==bytes;std::int32_t positive=0;
            if(good)for(std::int32_t i=0;i<s.values.count;++i){const auto v=s.received[static_cast<std::size_t>(i)];good=v<=200;positive+=signed32(v)>0;if(!good)break;}
            if(good&&positive>0){std::memcpy(s.retained.data(),s.received.data(),static_cast<std::size_t>(bytes));o.count=std::uint32_t(s.values.count);o.pending=1;o.valid=0;}
            else values_failed(o);
        }
        if(o.active_mode){
            if(s.auxiliary_bytes==16&&s.auxiliary_values[0]!=0xffffffffu&&s.auxiliary_values[1]<=100&&s.auxiliary_values[2]<=100&&s.auxiliary_values[3]<=1){o.data_valid=1;o.mode=s.auxiliary_values[2];o.read_stage=0;}
            else auxiliary_failed(o);
        }
        break;
    case 2:
        if(!valid_circle(s.outer,s.bounds.get())||!valid_circle(s.inner,s.bounds.get()))o.snapshot[1]=0;
        break;
    }
}
}
