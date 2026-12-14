#include "frame_followup.hpp"
#include <algorithm>
#include <xmmintrin.h>
#include <emmintrin.h>
namespace neptune::frame_followup {
namespace {
template<class T,class U>T bits(U u){static_assert(sizeof(T)==sizeof(U));T v;std::memcpy(&v,&u,sizeof(v));return v;}
bool greater(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b))!=0;}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t size,void* output){
    ++r.batch.count;memory::prepare_read(&r.batch.scatter,address,size,output,nullptr,r.system);
}
std::uint32_t adjusted(std::uint32_t position,std::uint32_t offset){
    const auto n=_mm_cvtepi32_ps(_mm_cvtsi32_si128(bits<std::int32_t>(offset)));
    return bits<std::uint32_t>(_mm_cvtss_f32(_mm_add_ss(_mm_set_ss(bits<float>(position)),n)));
}
}
void prepare_status(frame_reads::State& f,State& s,const frame_reads::Reader& r){
    if(!f.status.scheduled)return;
    const auto now=f.time.fast_ticks;
    const auto elapsed=bits<std::int64_t>(std::uint64_t(now)-std::uint64_t(s.status_last));
    const auto limit=std::min(bits<std::int64_t>(std::uint64_t(f.time.frame_interval)*2u),std::int64_t(150000));
    s.status_due=elapsed>limit;if(!s.status_due)return;s.status_last=now;
    read(r,f.status.guard+0x47c,4,&s.status_scalar);
    read(r,f.status.guard+0x490,8,s.status_position.data());
}
void prepare_entity(frame_reads::State& f,State& s,const frame_reads::Reader& r){
    if(f.entity.followup)read(r,f.entity.guard+0x40,0x28,s.entity_data.data());
}
void consume_status(frame_reads::State& f,State& s){
    if(f.status.scheduled&&s.status_due){
        const auto xy=_mm_set_ps(0.0f,0.0f,bits<float>(s.status_position[1]),bits<float>(s.status_position[0]));
        const auto abs=_mm_and_ps(xy,_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff)));
        const bool valid=(_mm_movemask_ps(_mm_cmplt_ps(abs,_mm_set1_ps(1.0e9f)))&3)==3;
        // Original JA rejects values below 100; unordered scalar alone is not
        // rejected. Position lanes use ordered CMPLTPS and do reject NaNs.
        if(greater(100.0f,bits<float>(s.status_scalar))||!valid)f.status.scheduled=0;
        else{s.status_position[0]=adjusted(s.status_position[0],f.world.index_a);
             s.status_position[1]=adjusted(s.status_position[1],f.world.index_b);}
    }
    f.entity.disabled=f.status.scheduled;
}
void consume_entity(frame_reads::State& f,State& s){
    if(f.entity.followup){
        float a,b;std::memcpy(&a,s.entity_data.data()+8,4);std::memcpy(&b,s.entity_data.data()+12,4);
        if(greater(1.0f,a)||greater(a,1080000.0f)||greater(1.0f,b)||greater(b,1080000.0f))f.entity.followup=0;
    }
    f.entity.immediate=f.entity.followup;
}
}
