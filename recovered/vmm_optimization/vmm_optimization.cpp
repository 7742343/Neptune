#include "vmm_optimization.hpp"
#include "../frame_window/frame_window.hpp"
#include <bit>
#include <immintrin.h>
#include <new>
namespace neptune::vmm_optimization {
namespace {
constexpr std::uint64_t option=0x4000000f00000000ull;
void report(const Api& api,Notice kind,double value,std::uint32_t second=0){
    if(api.notice)api.notice(api.user,kind,value,second);
}
std::int64_t clock_native(void* p){
    const auto& bindings=*static_cast<Bindings*>(p);LARGE_INTEGER value;
    QueryPerformanceCounter(&value);
    return frame::performance_ticks(value.QuadPart,bindings.clock_divisor);
}
void wait_native(void* p,std::uint32_t milliseconds){
    if(!milliseconds)return;
    const auto end=std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(clock_native(p))+static_cast<std::uint64_t>(milliseconds)*10u);
    while(clock_native(p)<end)_mm_pause();
}
void* allocate_native(void*,std::size_t n){return ::operator new(n);}
void release_native(void*,void* p){::operator delete(p);}
std::uint32_t sample_native(void* p,memory::Handle handle,std::uint64_t* pages,std::uint32_t wanted){
    auto& b=*static_cast<Bindings*>(p);
    return vmm_sampling::sample_pages(handle,pages,wanted,b.random_state,b.sampling);
}
void notice_native(void* p,Notice kind,double first,std::uint32_t second){
    auto& b=*static_cast<Bindings*>(p);if(b.notice)b.notice(b.notice_user,kind,first,second);
}
float speed_from(std::uint64_t bytes,std::uint64_t elapsed){
    // DIV is unsigned, while the following CVTSI2SS interprets the quotient
    // as signed. Keep the two rounded MULSS operations, not a double formula.
    const auto quotient=(bytes*10000000ull)/elapsed;
    float result=static_cast<float>(std::bit_cast<std::int64_t>(quotient));
    result*=1.0f/1024.0f;result*=1.0f/1024.0f;return result;
}
}
const char* notice_format(Notice kind){
    switch(kind){
    case Notice::sample_short:return "[dma_heino_1_2_optimize] sampled only %u/%u physical pages, abort bench (return 2: physmem map unavailable, NOT 'not h1.2')";
    case Notice::entire_speed:return "[dma_heino_1_2_optimize] entired speed: %0.2f MB/s";
    case Notice::segment_speed:return "[dma_heino_1_2_optimize] segment speed: %0.2f MB/s";
    case Notice::relative_scale:return "[dma_heino_1_2_optimize] relativescale: %0.2f %%";
    }
    return nullptr;
}
std::uint32_t optimize(memory::Handle handle,float& speed,const Api& api){
    speed=0;std::uint64_t previous=0;
    if(!api.get(handle,option,&previous))return 0;
    auto* pages=static_cast<std::uint64_t*>(api.allocate(api.user,29*sizeof(std::uint64_t)));
    const auto sampled=api.sample(api.user,handle,pages,29);
    if(sampled<29){report(api,Notice::sample_short,sampled,29);api.release(api.user,pages);return 2;}
    const auto scatter=api.initialize(handle,0xffffffffu,0x101);
    auto* buffer=static_cast<std::uint8_t*>(api.allocate(api.user,29*4096));
    std::uint64_t durations[2]{},bytes=0;
    for(std::uint32_t count=17;count<=29;++count){
        for(std::uint32_t mode=0;mode<2;++mode){
            api.set(handle,option,mode);
            for(std::uint32_t iteration=0;iteration<4;++iteration){
                for(std::uint32_t i=0;i<count;++i)api.prepare(scatter,pages[i],4096,buffer+i*4096,nullptr);
                const auto start=static_cast<std::uint64_t>(api.clock(api.user));
                api.execute(scatter);
                durations[mode]+=static_cast<std::uint64_t>(api.clock(api.user))-start;
                api.clear(scatter,0xffffffffu,0x101);
            }
            api.wait(api.user,2000);
        }
        bytes+=static_cast<std::uint64_t>(count)*4096u*4u;
    }
    api.close(scatter);api.release(api.user,pages);api.release(api.user,buffer);
    const float entire=speed_from(bytes,durations[0]);
    const float segment=speed_from(bytes,durations[1])+0.001f;
    report(api,Notice::entire_speed,entire);report(api,Notice::segment_speed,segment);
    report(api,Notice::relative_scale,(entire*100.0f)/segment);
    speed=_mm_cvtss_f32(_mm_max_ss(_mm_set_ss(segment),_mm_set_ss(entire)));
    const std::uint32_t selected=entire/segment<=0.58f?1u:0u;
    api.set(handle,option,selected);return selected;
}
Api bind(Bindings& bindings){
    const auto& table=vmm_runtime::exports();Api api{};
#define B(field,name) api.field=table.get<decltype(api.field)>(vmm_runtime::Export::name)
    B(get,VMMDLL_ConfigGet);B(set,VMMDLL_ConfigSet);B(initialize,VMMDLL_Scatter_Initialize);
    B(prepare,VMMDLL_Scatter_PrepareEx);B(execute,VMMDLL_Scatter_ExecuteRead);
    B(clear,VMMDLL_Scatter_Clear);B(close,VMMDLL_Scatter_CloseHandle);
#undef B
    api.user=&bindings;api.allocate=allocate_native;api.release=release_native;
    api.sample=sample_native;api.clock=clock_native;api.wait=wait_native;api.notice=notice_native;return api;
}
}
