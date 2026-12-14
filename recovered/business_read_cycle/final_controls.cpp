#include "final_controls.hpp"
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T option(const config::Storage& o,std::uint32_t r){T v;std::memcpy(&v,o.values.data()+r-0x2a60e0,sizeof(v));return v;}
bool enabled(const config::Storage& o,std::uint32_t r){return option<std::uint8_t>(o,r)!=0;}
float integer(std::int32_t x){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),x));}
float div(float x,float y){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(x),_mm_set_ss(y)));}
float mul(float x,float y){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(x),_mm_set_ss(y)));}
}
FinalControlDecision prepare_final_controls(FinalControlState& state,std::uint8_t& vehicle_selected,
    const frame_reads::State& frame,const ObjectState& object,const config::Storage& options,ui::interaction::Keys& keys){
    const auto& p=object.previous_config;const auto& r=object.current_results;
    std::uint32_t ammunition;std::memcpy(&ammunition,r.data()+0x2b,sizeof(ammunition));
    if(frame.chains.blocked||!frame.controls.ready_a||(p[0]&&!ammunition&&enabled(options,0x2a6136))||(r[2]==2&&enabled(options,0x2a6137))){
        vehicle_selected=0;return {FinalControlRoute::after_aim,false};
    }
    float base=0.f;
    if(p[2]){if(enabled(options,0x2a6130))base=25.f;}
    else if(p[1]||p[3]==13){if(enabled(options,0x2a6132))base=p[3]==13?100.f:integer(option<std::int16_t>(options,0x2a6114));}
    else if(p[3]==1){if(enabled(options,0x2a6131))base=25.f;}
    else if(enabled(options,r[0xa0]?0x2a612e:0x2a612f))base=30.f;
    state.distance_limit=mul(div(integer(option<std::int16_t>(options,0x2a6118)),25.f),base);
    const auto pressed=[&](std::uint32_t rva){return ui::interaction::combined_key(keys,option<std::int16_t>(options,rva))!=0;};
    bool held=false,toggle=false;
    if(!pressed(0x2a610c)){
        std::uint32_t first,second,latch;
        if(r[0xa0]){first=0x2a60fc;second=0x2a60fe;latch=0x2a6120;}
        else if(p[2]){first=0x2a6104;second=0x2a6106;latch=0x2a6122;}
        else if(p[1]||p[3]==13){first=0x2a6108;second=0x2a610a;latch=0x2a6123;}
        else{first=0x2a6100;second=0x2a6102;latch=0x2a6121;}
        held=pressed(first)||pressed(second);toggle=enabled(options,latch);
    }
    const auto invert=pressed(p[2]?0x2a611e:r[0xa0]?0x2a611a:0x2a611c);
    state.preferred_bone_mask=(toggle!=invert)?16u:4u;
    const auto setting=p[2]?0x2a613c:p[1]||p[3]==13?0x2a613e:r[0xa0]?0x2a6138:0x2a613a;
    state.smoothing=div(integer(option<std::int16_t>(options,setting)),100.f);
    state.auto_fire=p[2]?option<std::uint8_t>(options,0x2a6188):p[1]?option<std::uint8_t>(options,0x2a6189):p[3]==13?1:option<std::uint8_t>(options,r[0xa1]?0x2a6187:0x2a6186);
    return {FinalControlRoute::select_target,held};
}
}
