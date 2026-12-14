#include "render_options.hpp"
#include "../local_validation/local_validation.hpp"
#include "../memory_batch/memory_batch.hpp"
#include <atomic>
#include <cstring>
#include <immintrin.h>
#include <string>
namespace neptune::render_options {
namespace {
template<class T>void persist(const Store& io,const char* key,const T& value){io.write(io.user,key,&value,static_cast<std::uint32_t>(sizeof(value)));}
float ratio(std::int32_t width,std::int32_t height,std::uint16_t custom_width,std::uint16_t custom_height){
    const auto x=_mm_cvtsi32_ss(_mm_setzero_ps(),width),y=_mm_cvtsi32_ss(_mm_setzero_ps(),height);
    const auto w=_mm_cvtsi32_ss(_mm_setzero_ps(),static_cast<std::int16_t>(custom_width)),h=_mm_cvtsi32_ss(_mm_setzero_ps(),static_cast<std::int16_t>(custom_height));
    return _mm_cvtss_f32(_mm_mul_ss(_mm_div_ss(y,h),_mm_div_ss(w,x)));
}
}
std::uint32_t optimization_value(const State& s) noexcept{
    return std::atomic_ref<const std::uint32_t>(s.super_optimization).load(std::memory_order_relaxed);
}
void set_optimization(State& s,std::uint32_t value) noexcept{
    std::atomic_ref<std::uint32_t>(s.super_optimization).store(value,std::memory_order_relaxed);
}
void bind_optimization(memory::System& memory,const State& state) noexcept{
    memory.optimization_user=&state;
    memory.read_optimization=[](const void* p){return optimization_value(*static_cast<const State*>(p));};
}
bool commit(State& s,std::int32_t window_width,std::int32_t window_height,const Store& io){
    if(s.custom_resolution!=s.edit_custom_resolution){s.custom_resolution=s.edit_custom_resolution;persist(io,"custom_resolution_enable",s.custom_resolution);}
    if(local_validation::parse_resolution(s.edit_resolution.data(),&s.custom_width,&s.custom_height)){
        const auto n=std::char_traits<char16_t>::length(s.edit_resolution.data());
        const auto previous=std::char_traits<char16_t>::length(s.resolution.data());
        if(n!=previous||std::memcmp(s.resolution.data(),s.edit_resolution.data(),n*2)){
            std::memcpy(s.resolution.data(),s.edit_resolution.data(),(n+1)*2);
            io.write(io.user,"custom_resolution",s.resolution.data(),static_cast<std::uint32_t>((n+1)*2));
        }
    }
    s.aspect_scale=s.custom_resolution?ratio(window_width,window_height,s.custom_width,s.custom_height):1.0f;
    if(s.topmost!=s.edit_topmost){
        if(!s.transparent){s.topmost=s.edit_topmost;persist(io,"topmost_window",s.topmost);return true;}
        s.edit_topmost=1;
    }
    if(s.transparent!=s.edit_transparent){
        s.transparent=s.edit_transparent;persist(io,"transparent_window",s.transparent);
        s.edit_topmost=1;s.topmost=s.edit_topmost;persist(io,"topmost_window",s.topmost);return true;
    }
    if(s.monitor!=s.edit_monitor){s.monitor=s.edit_monitor;persist(io,"monitor_index",s.monitor);return true;}
    if(s.draw_fps!=s.edit_draw_fps){s.draw_fps=s.edit_draw_fps;persist(io,"draw_fps",s.draw_fps);}
    if(s.fps_limit!=s.edit_fps_limit){
        const auto minimum=static_cast<std::int16_t>(s.maximum_frequency);
        if(s.edit_fps_limit<minimum)s.edit_fps_limit=minimum;
        if(s.fps_limit!=s.edit_fps_limit){s.fps_limit=s.edit_fps_limit;persist(io,"fps_limit",s.fps_limit);}
    }
    if(s.multi_processor!=s.edit_multi_processor){s.multi_processor=s.edit_multi_processor;persist(io,"muti_processor",s.multi_processor);}
    if(static_cast<std::uint8_t>(optimization_value(s)!=0)!=s.edit_super_optimization){
        const std::uint32_t value=s.edit_super_optimization!=0;
        set_optimization(s,value);persist(io,"super_optim_0515",value);
    }
    return false;
}
void* menu_field(State& s,std::uint32_t rva,std::size_t width)noexcept{
    switch(rva){
    case 0x2e8686:if(width<=sizeof(s.edit_custom_resolution))return &s.edit_custom_resolution;break;
    case 0x2e8688:if(width<=sizeof(s.edit_resolution))return s.edit_resolution.data();break;
    case 0x2e86bd:if(width<=sizeof(s.edit_topmost))return &s.edit_topmost;break;
    case 0x2e86bf:if(width<=sizeof(s.edit_transparent))return &s.edit_transparent;break;
    case 0x2e86c1:if(width<=sizeof(s.edit_draw_fps))return &s.edit_draw_fps;break;
    case 0x2e86c4:if(width<=sizeof(s.edit_fps_limit))return &s.edit_fps_limit;break;
    case 0x2e86c7:if(width<=sizeof(s.edit_multi_processor))return &s.edit_multi_processor;break;
    case 0x2e8792:if(width<=sizeof(s.edit_monitor))return &s.edit_monitor;break;
    case 0x5e8ee8:if(width<=sizeof(s.edit_super_optimization))return &s.edit_super_optimization;break;
    default:break;
    }return nullptr;
}
}
