#include "vmm_sampling.hpp"
#include "../startup_environment/startup_environment.hpp"
#include <algorithm>
#include <array>
#include <cstring>
namespace neptune::vmm_sampling {
namespace {
void sleep_native(std::uint32_t ms){::Sleep(ms);}
void report(const Api& api,Notice code,std::uint32_t first=0,std::uint32_t second=0){
    api.notice(api.notice_user,code,first,second);
}
}
const char* notice_format(Notice code){
    switch(code){
    case Notice::vmm_truncated:return "[dma_bench_sample_pages] vmm map: %u ranges truncated to %u";
    case Notice::vmm_map:return "[dma_bench_sample_pages] vmm map: %u ranges%s";
    case Notice::leech_map:return "[dma_bench_sample_pages] LC map fallback: %u ranges (coarse probe source may include MMIO holes; timing less reliable)";
    case Notice::leech_truncated:return "[dma_bench_sample_pages] LC map: %u ranges truncated to %u";
    default:return "[dma_bench_sample_pages] no physmem map (vmm + LC), abort (h1.2 bench / tiny-probe skipped)";
    }
}
const char* refreshed_suffix(){return " (via refresh retry)";}
std::uint32_t sample_pages(memory::Handle handle,std::uint64_t* output,std::uint32_t wanted,
                           std::uint32_t& random_state,const Api& api){
    PhysicalMap* map=nullptr;std::uint32_t refreshed=0,count=0;
    api.map(handle,&map); // Initial return value is deliberately not consulted.
    if(map&&!map->count){api.vmm_free(map);map=nullptr;}
    if(!map){
        for(std::uint32_t attempt=1;attempt<=4;++attempt){
            if(!api.set(handle,0x2003000500000000ull,1))break;
            api.sleep(250);const auto ok=api.map(handle,&map);
            if(ok&&map&&map->count){refreshed=attempt;break;}
            if(map){api.vmm_free(map);map=nullptr;}
        }
    }
    std::array<Range,64> ranges{};
    if(map){
        std::uint32_t nonempty=0;
        for(std::uint32_t i=0;i<map->count;++i){
            if(!map->ranges[i].size)continue;
            ++nonempty;if(count<64)ranges[count++]=map->ranges[i];
        }
        if(nonempty>64)report(api,Notice::vmm_truncated,nonempty,64);
        api.vmm_free(map);
        if(count)report(api,Notice::vmm_map,count,refreshed!=0);
    }
    if(!count){
        if(api.command){
            std::uint64_t leech=0;void* bytes=nullptr;std::uint32_t size=0;
            if(api.get(handle,0x4000001000000000ull,&leech)&&leech){
                const auto ok=api.command(leech,0x4000040000000000ull,0,nullptr,&bytes,&size);
                if(ok&&bytes&&size>=sizeof(LeechRange)){
                    std::uint32_t nonempty=0;
                    for(std::uint32_t i=0;i<size/sizeof(LeechRange);++i){
                        LeechRange r;std::memcpy(&r,static_cast<const std::uint8_t*>(bytes)+i*sizeof(r),sizeof(r));
                        if(!r.size)continue;
                        ++nonempty;if(count<64)ranges[count++]={r.base,r.size};
                    }
                    report(api,Notice::leech_map,count);
                    if(nonempty>64)report(api,Notice::leech_truncated,nonempty,64);
                }
            }
            if(bytes&&api.leech_free)api.leech_free(bytes);
        }
        if(!count){report(api,Notice::unavailable);return 0;}
    }
    std::uint64_t minimum=~std::uint64_t(0),maximum=0;
    for(std::uint32_t i=0;i<count;++i){minimum=std::min(minimum,ranges[i].base);maximum=std::max(maximum,ranges[i].base+ranges[i].size);}
    std::uint64_t leech=0,value=0;
    if(api.read&&api.get(handle,0x4000001000000000ull,&value)&&value)leech=value;
    std::uint32_t sampled=0,budget=wanted*8u+0x400u;
    std::array<std::uint8_t,4096> scratch;
    while(sampled<wanted){
        const auto remaining=budget--;if(!remaining||maximum-minimum==0)break;
        const auto upper=recovered::next_random_word_inferred(random_state);
        const auto lower=recovered::next_random_word_inferred(random_state);
        const auto random=(static_cast<std::uint64_t>(upper)<<32)|lower;
        const auto address=(minimum+random%(maximum-minimum))&~std::uint64_t(4095);
        if(address<0x1000000)continue;
        for(std::uint32_t i=0;i<count;++i){
            if(address<ranges[i].base||address+4096>ranges[i].base+ranges[i].size)continue;
            if(!leech||api.read(leech,address,4096,scratch.data()))output[sampled++]=address;
            break;
        }
    }
    return sampled;
}
Api bind(void* user,void(*notice)(void*,Notice,std::uint32_t,std::uint32_t)){
    const auto& table=vmm_runtime::exports();Api api{};
#define B(field,name) api.field=table.get<decltype(api.field)>(vmm_runtime::Export::name)
    B(map,VMMDLL_Map_GetPhysMem);B(vmm_free,VMMDLL_MemFree);B(get,VMMDLL_ConfigGet);B(set,VMMDLL_ConfigSet);
    B(command,LcCommand);B(leech_free,LcMemFree);B(read,LcRead);
#undef B
    api.sleep=sleep_native;api.notice_user=user;api.notice=notice;return api;
}
}
