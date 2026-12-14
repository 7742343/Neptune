#include "peripheral_reads.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace neptune::peripheral_reads {
namespace {
std::int64_t elapsed(std::int64_t a,std::int64_t b){
    auto u=std::uint64_t(a)-std::uint64_t(b);std::int64_t v;std::memcpy(&v,&u,8);return v;
}
bool due(std::int64_t delta,float frame){
    // Exactly CVTSI2SS(int64), DIVSS(frame,6), COMISS ordered >; keep float
    // rounding, NaN and the original thread's MXCSR instead of double math.
    const auto time=_mm_cvtsi64_ss(_mm_setzero_ps(),delta);
    const auto limit=_mm_div_ss(_mm_set_ss(frame),_mm_set_ss(6.0f));
    return _mm_comigt_ss(time,limit)!=0;
}
}
std::uint32_t prepare(State& s,Buffers output,memory::Scatter* scatter,std::int64_t now,const memory::System& api){
    s.due=s.force_value()||due(elapsed(now,s.last),s.frame_interval);
    if(!s.due)return 0;
    const auto mode=s.mode_value();
    s.phase=mode&&s.layout_value()==2;s.last=now;
    auto* buffer=s.phase?output.temporary:output.samples+static_cast<unsigned>(s.buffer_counter%3u)*0x40u;
    memory::prepare_read(scatter,s.source,64,buffer,&s.buffer_bytes,api);
    s.buffer_scheduled=1;
    s.pointer_scheduled=s.force_value()||s.read_flag4_value()||s.read_flagf0_value()||s.read_flag00_value()||s.read_flag05;
    std::uint32_t count=1;
    if(s.pointer_scheduled){
        memory::prepare_read(scatter,s.pointer_source,8,&s.pointer_result[s.phase!=0],&s.pointer_bytes,api);++count;
    }
    // Query status 3+ changes cadence; it does not disable queries.
    s.query_scheduled=s.mode_value()&&elapsed(now,s.last_query)>(s.query_status<3?5000000:20000000);
    if(s.query_scheduled){
        s.last_query=now;
        memory::prepare_read(scatter,s.query_base_value()+s.query_offset_value(),4,&s.query_result,&s.query_bytes,api);++count;
    }
    return count;
}
std::uint32_t prepare(State& s,memory::Scatter* scatter,std::int64_t now,const memory::System& api){return prepare(s,buffers(s),scatter,now,api);}
}
