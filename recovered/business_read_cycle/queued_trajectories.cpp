#include "queued_trajectories.hpp"
#include "launch_preview.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle::trajectory {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
bool above(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b))!=0;}
template<class T>T request_field(const Request& r,unsigned offset){T x;std::memcpy(&x,r.bytes.data()+offset,sizeof(x));return x;}
template<class T>T option(const config::Storage& c,unsigned r){T x;std::memcpy(&x,c.values.data()+r-0x2a60e0,sizeof(x));return x;}
std::uint32_t color565(std::uint16_t v){return 0xff000000u|((v&31u)*255u/31u<<16)|(((v>>5)&63u)*255u/63u<<8)|((v>>11)&31u)*255u/31u;}
}
Parameters parameters_from_request(const Request& r){
    Parameters p{};std::memcpy(&p,r.bytes.data(),0x1c);
    std::memcpy(reinterpret_cast<std::uint8_t*>(&p)+0x4e0,r.bytes.data()+0x1c,0x2c);
    return p;
}
void initialize_slot(Slot& slot,geometry::HitContext& hit,geometry::OcclusionContext& occlusion){
    LaunchPreviewState result{};const auto parameters=parameters_from_request(slot.request);
    const auto pitch=request_field<float>(slot.request,0x48),yaw=request_field<float>(slot.request,0x4c);
    const SimulationOutput output{&result.endpoint,result.samples.data(),&result.sample_count,&result.time,
        result.hit_points.data(),result.hit_normals.data(),&result.hit_count,result.hit_times.data(),
        result.tangent_first.data(),result.tangent_second.data()};
    simulate(parameters,parameters.targets[0],pitch,yaw,output,1,1,hit,occlusion);
    result.pitch=pitch;result.yaw=yaw;
    std::memcpy(slot.computed.data(),&result,sizeof(result));slot.initialized=1;
}
void display_slots(Slots& slots,float now,std::uint32_t path_color,float thickness,
    float radius,std::uint32_t hit_color,std::uint8_t latest_only,draw::Writer& writer,
    const AimProjectionContext& projection,geometry::HitContext& hit,geometry::OcclusionContext& occlusion){
    if(!any(slots))return;
    const auto hit_radius=maximum(5.f,radius);
    for(auto& slot:slots.entries){
        if(!slot.active)continue;
        const auto elapsed=sub(now,request_field<float>(slot.request,0x50));
        if(above(0.f,elapsed))continue;
        if(!slot.initialized)initialize_slot(slot,hit,occlusion);
        LaunchPreviewState result;std::memcpy(&result,slot.computed.data(),sizeof(result));
        if(result.sample_count<=1){slot.active=0;continue;}
        auto limit=result.time;
        const auto selected=request_field<float>(slot.request,0x58),duration=request_field<float>(slot.request,0x54);
        if(above(selected,0.f))limit=minimum(selected,limit);
        if(above(duration,0.f))limit=minimum(duration,limit);
        if(above(elapsed,add(limit,.1f))){slot.active=0;continue;}
        const auto start=maximum(elapsed,.05f);draw::Point previous{};bool previous_valid=false;
        for(std::int32_t i=0;i<result.sample_count;++i){
            const auto& sample=result.samples[i];
            if(above(start,sample.time)){previous_valid=false;continue;}
            if(above(sample.time,limit))break;
            draw::Point current{};const auto valid=project_in_viewport(sample.point.data(),current,projection);
            if(valid&&previous_valid){
                const auto dx=sub(current.x,previous.x),dy=sub(current.y,previous.y);
                if(above(4.f,add(mul(dy,dy),mul(dx,dx))))continue;
                draw::op02(writer,previous,current,path_color,thickness);
            }
            previous=current;previous_valid=valid;
        }
        draw_hits(result.hit_points.data(),result.tangent_first.data(),result.tangent_second.data(),
            result.hit_count,result.hit_times.data(),elapsed,limit,hit_color,thickness,hit_radius,
            latest_only,writer,projection);
    }
}
void output_queued(Slots& slots,const config::Storage& options,float now,float incoming_scale,
    draw::Writer& writer,const AimProjectionContext& projection,geometry::HitContext& hit,geometry::OcclusionContext& occlusion){
    if(!option<std::uint8_t>(options,0x2a6160)){clear(slots);return;}
    const auto thickness=mul(projection.metrics.ui_scale,incoming_scale);
    const auto radius=_mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),option<std::int16_t>(options,0x2a6170)));
    display_slots(slots,now,color565(option<std::uint16_t>(options,0x2a616c)),thickness,radius,
        color565(option<std::uint16_t>(options,0x2a6172)),option<std::uint8_t>(options,0x2a6174),
        writer,projection,hit,occlusion);
}
}
