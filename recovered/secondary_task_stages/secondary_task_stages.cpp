#include "secondary_task_stages.hpp"
#include <algorithm>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::secondary_task_stages {
namespace {
namespace R=frame_reads;
using Node=secondary_tasks::Node;
bool pointer(std::uint64_t v){return !(v&0xffff800000000007ull)&&(v&0x7fffffff0000ull);}
std::int32_t signed32(std::uint32_t v){std::int32_t s;std::memcpy(&s,&v,4);return s;}
void read(const R::Reader& r,std::uint64_t address,std::uint32_t bytes,void* out){++r.batch.count;memory::prepare_read(&r.batch.scatter,address,bytes,out,nullptr,r.system);}
void invalidate(Node& n){R::store(n,0,std::uint64_t(0));R::store(n,0xf,std::uint8_t(0));}
__m128 load_float(const Node& n,std::size_t off){return _mm_set_ss(R::load<float>(n,off));}
bool equal(__m128 a,__m128 b){return (_mm_movemask_ps(_mm_cmpeq_ss(a,b))&1)!=0;}
}
void prepare(secondary_tasks::State& task,State& s,const R::Reader& r){
    if(!task.active)return;
    if(task.phase==0){
        s.end=static_cast<std::uint32_t>(std::min(task.due_count,signed32(task.index+task.batch_size)));
        for(auto i=signed32(task.index);i<signed32(s.end);++i){auto& n=*task.due[i];const auto address=R::load<std::uint64_t>(n,0);
            read(r,address+0x268,12,n.bytes.data()+0x30);read(r,address+0x588,12,n.bytes.data()+0x68);
        }
    }else if(task.phase==1){
        for(auto i=signed32(task.index);i<signed32(s.end);++i){auto& n=*task.due[i];if(!R::load<std::uint8_t>(n,0xf))continue;
            read(r,R::load<std::uint64_t>(n,0x30),8,n.bytes.data()+0x40);
            read(r,R::load<std::uint64_t>(n,0x68),R::load<std::uint32_t>(n,0x70)<<3,R::load<void*>(n,0x78));
        }
    }else if(task.phase==2){
        for(auto i=signed32(task.index);i<signed32(s.end);++i){auto& n=*task.due[i];if(!R::load<std::uint8_t>(n,0xf))continue;
            if(R::load<std::uint8_t>(n,0xd)&&R::load<std::uint8_t>(n,0x10))continue;
            read(r,R::load<std::uint64_t>(n,0x48)+0x220,12,n.bytes.data()+0x50);
        }
    }
}
void consume(secondary_tasks::State& task,State& s,const R::State& frame,const secondary_tasks::Memory& memory){
    if(!task.active)return;
    if(task.phase==0){
        bool none=true;
        for(auto i=signed32(task.index);i<signed32(s.end);++i){auto& n=*task.due[i];const auto count=R::load<std::uint32_t>(n,0x70);
            if(!pointer(R::load<std::uint64_t>(n,0x30))||R::load<std::uint32_t>(n,0x38)-1u>999u||!pointer(R::load<std::uint64_t>(n,0x68))||count>1000u){invalidate(n);continue;}
            none=false;R::store(n,0xf,std::uint8_t(1));const auto capacity=R::load<std::int32_t>(n,0x84);
            if(capacity<signed32(count)){
                const auto bytes=std::size_t(std::int64_t(signed32(count)))*8;auto* old=R::load<void*>(n,0x78);
                auto* data=capacity?memory.reallocate(memory.user,old,bytes):memory.allocate(memory.user,bytes);
                R::store(n,0x78,data);R::store(n,0x84,R::load<std::uint32_t>(n,0x70));
            }
        }
        if(none)task.phase=2;
    }else if(task.phase==1){
        bool none=true;
        for(auto i=signed32(task.index);i<signed32(s.end);++i){auto& n=*task.due[i];if(!R::load<std::uint8_t>(n,0xf))continue;
            const auto pointer_value=R::load<std::uint64_t>(n,0x40);if(!pointer(pointer_value)){invalidate(n);continue;}
            R::store(n,0x48,pointer_value);R::store(n,0x80,std::uint32_t(0));
            for(std::int32_t j=0;j<R::load<std::int32_t>(n,0x70);++j){auto* data=R::load<std::uint64_t*>(n,0x78);const auto value=data[j];if(pointer(value)){
                const auto at=R::load<std::uint32_t>(n,0x80);data[at]=value;R::store(n,0x80,at+1u);
            }}
            if(R::load<std::uint32_t>(n,0x70)&&!R::load<std::uint32_t>(n,0x80)){invalidate(n);continue;}
            if(R::load<std::uint8_t>(n,0xd)&&R::load<std::uint8_t>(n,0x10)){R::store(n,0xf,std::uint8_t(0));R::store(n,0x18,frame.time.milliseconds);}
            else none=false;
        }
        if(none)task.phase=2;
    }else if(task.phase==2){
        const auto absolute=_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff));const auto limit=_mm_castsi128_ps(_mm_set1_epi32(0x4e6e6b28));
        for(auto i=signed32(task.index);i<signed32(s.end);++i){auto& n=*task.due[i];if(!R::load<std::uint8_t>(n,0xf))continue;
            const auto ready=R::load<std::uint8_t>(n,0xd);
            if(ready&&R::load<std::uint8_t>(n,0x10)){R::store(n,0x18,frame.time.milliseconds);continue;}
            const auto xyz=_mm_set_ps(0,R::load<float>(n,0x58),R::load<float>(n,0x54),R::load<float>(n,0x50));const auto magnitude=_mm_and_ps(xyz,absolute);
            const bool valid=(_mm_movemask_ps(_mm_cmplt_ps(magnitude,limit))&7)==7&&(_mm_movemask_ps(_mm_cmplt_ps(_mm_setzero_ps(),magnitude))&7);
            if(!valid){
                if(ready){const auto failures=std::uint8_t(R::load<std::uint8_t>(n,0x11)+1u);R::store(n,0x11,failures);if(failures<3){std::memcpy(n.bytes.data()+0x50,n.bytes.data()+0x5c,12);R::store(n,0x18,frame.time.milliseconds);continue;}}
                invalidate(n);continue;
            }
            const auto x=_mm_add_ss(_mm_cvtepi32_ps(_mm_cvtsi32_si128(signed32(frame.world.index_a))),load_float(n,0x50));
            const auto y=_mm_add_ss(_mm_cvtepi32_ps(_mm_cvtsi32_si128(signed32(frame.world.index_b))),load_float(n,0x54));const auto z=load_float(n,0x58);
            R::store(n,0x50,_mm_cvtss_f32(x));R::store(n,0x54,_mm_cvtss_f32(y));
            if(ready&&(!equal(load_float(n,0x5c),x)||!equal(load_float(n,0x60),y)||!equal(load_float(n,0x64),z))){R::store(n,0x10,std::uint8_t(1));R::store(n,0x20,frame.time.milliseconds);}
            std::memcpy(n.bytes.data()+0x5c,n.bytes.data()+0x50,12);R::store(n,0xd,std::uint8_t(1));R::store(n,0x18,frame.time.milliseconds);R::store(n,0x11,std::uint8_t(0));R::store(n,0x28,frame.time.milliseconds);
        }
    }
}
}
