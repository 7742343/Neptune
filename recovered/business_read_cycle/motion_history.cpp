#include "motion_history.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
std::int64_t subtract(std::int64_t a,std::int64_t b){return std::bit_cast<std::int64_t>(std::bit_cast<std::uint64_t>(a)-std::bit_cast<std::uint64_t>(b));}
void velocity(MotionHistory& state,const std::array<float,3>& point,const std::array<float,3>& old,std::int64_t elapsed){
    const auto seconds=_mm_div_ss(_mm_cvtsi64_ss(_mm_setzero_ps(),elapsed),_mm_set_ss(1000.0f));
    for(std::size_t i=0;i<3;++i)state.velocity[i]=_mm_cvtss_f32(_mm_div_ss(_mm_sub_ss(_mm_set_ss(point[i]),_mm_set_ss(old[i])),seconds));
}
}
void update_motion(MotionHistory& state,std::uint64_t identity,std::int64_t timestamp,const std::array<float,3>& point){
    if(!identity&&state.identity){state.identity=0;return;}
    if(state.identity==identity){
        if(state.last_timestamp==timestamp)return;
        state.last_timestamp=timestamp;
        const auto elapsed=subtract(timestamp,state.first_timestamp);
        if(elapsed>=20){
            if(elapsed<=144)velocity(state,point,state.initial_position,elapsed);
            else{
                auto sample_time=subtract(timestamp,144);
                while(sample_time>=state.first_timestamp){
                    const auto index=static_cast<std::uint32_t>(sample_time)&511u;
                    if(state.valid[index]&&state.records[index].timestamp==sample_time){
                        velocity(state,point,state.records[index].position,subtract(timestamp,sample_time));break;
                    }
                    sample_time=subtract(sample_time,1);
                }
            }
        }
    }else{
        state.identity=identity;state.velocity={0,0,0};
        std::memcpy(state.initial_position.data(),point.data(),12);
        state.first_timestamp=timestamp;state.last_timestamp=timestamp;state.valid.fill(0);
    }
    const auto index=static_cast<std::uint32_t>(timestamp)&511u;
    state.records[index].timestamp=timestamp;
    std::memcpy(state.records[index].position.data(),point.data(),12);state.valid[index]=1;
}
void update_selected_motion(MotionHistory& state,const frame_reads::State& frame){
    const auto timestamp=_mm_cvttss_si64(_mm_mul_ss(_mm_set_ss(std::bit_cast<float>(frame.world.fallback_count)),_mm_set_ss(1000.0f)));
    update_motion(state,business::field<std::uint64_t>(*frame.selection.actor,8),timestamp,business::field<std::array<float,3>>(*frame.selection.actor,0x368));
}
}
