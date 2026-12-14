#include "shared_data.hpp"
#include <array>
#include <cstring>

namespace neptune::vmm_discovery {
namespace {
template<class T>T load(const std::uint8_t* bytes){T result;std::memcpy(&result,bytes,sizeof(result));return result;}
bool close_startup_time(std::uint64_t first,std::uint64_t second){
    // Original 64-bit subtraction/negation wraps, then compares SIGNED.
    // In particular abs(INT64_MIN) remains negative and passes the threshold.
    const auto difference=first-second;
    const auto magnitude=(difference>>63)?std::uint64_t(0)-difference:difference;
    return magnitude==UINT64_C(0x8000000000000000)||magnitude<UINT64_C(10000000);
}
}
std::int32_t read_shared_data(SharedData& out,const Memory& memory,const recovered::StartupEnvironment& registry){
    std::array<std::uint8_t,0xa80> buffer;
    std::uint32_t read;
    if(!memory.read(memory.handle,memory.pid,UINT64_C(0xfffff78000000000),buffer.data(),
                    static_cast<std::uint32_t>(buffer.size()),&read,0))return -1;
    if(read!=buffer.size())return -2;
    out.build=load<std::uint32_t>(buffer.data()+0x260);
    out.feature_2e8=load<std::uint32_t>(buffer.data()+0x2e8);
    out.startup_time=load<std::uint64_t>(buffer.data()+0x14)-load<std::uint64_t>(buffer.data()+8);
    out.boot_id=load<std::uint32_t>(buffer.data()+0x2c4);
    using recovered::RegistryArea;
    registry.delete_value(registry.context,RegistryArea::neptune,"ntbuildlab");
    registry.delete_value(registry.context,RegistryArea::neptune,"systemstartuptime");
    registry.delete_value(registry.context,RegistryArea::neptune,"DMANtBuildLab");
    std::uint64_t cached_time;
    std::uint32_t cached_boot;
    out.cache_valid=recovered::read_binary_setting_inferred(registry,RegistryArea::neptune,
                        "DMASystemStartUpTime",&cached_time,8,true)
        &&close_startup_time(out.startup_time,cached_time)
        &&recovered::read_binary_setting_inferred(registry,RegistryArea::neptune,
                        "DMABootId",&cached_boot,4,true)
        &&cached_boot==out.boot_id;
    return 0;
}
std::uint32_t read_field_35c(std::uint64_t process,const KernelOffsets& offsets,const Memory& memory){
    std::uint32_t value;
    return memory.read(memory.handle,memory.pid,process+offsets.fields[1],&value,4,nullptr,0)?value:0;
}
std::uint32_t read_field_364(std::uint64_t process,const KernelOffsets& offsets,const Memory& memory){
    std::uint32_t value;
    return memory.read(memory.handle,memory.pid,process+offsets.fields[3],&value,4,nullptr,0)?value:0;
}
std::uint64_t read_aligned_field_374(std::uint64_t process,const KernelOffsets& offsets,const Memory& memory){
    std::uint64_t value;std::uint32_t read;
    if(!memory.read(memory.handle,memory.pid,process+offsets.fields[7],&value,8,&read,0)
        ||read!=8||(value&3))return 0;
    return value;
}
char* read_process_name(std::uint64_t process,char output[16],const KernelOffsets& offsets,const Memory& memory){
    std::uint32_t read;
    const auto success=memory.read(memory.handle,memory.pid,process+offsets.fields[9],output,15,&read,0);
    output[success&&read==15?15:0]=0;
    return output;
}
std::uint64_t next_process(std::uint64_t process,std::uint16_t& counter,std::uint64_t head,
                           const KernelOffsets& offsets,const Memory& memory){
    if(!process){counter=0;return head;}
    counter=static_cast<std::uint16_t>(counter+1u);
    if(counter==0xffffu){counter=0;return head;}
    std::uint64_t link;std::uint32_t read;
    const auto offset=offsets.fields[8];
    if(memory.read(memory.handle,memory.pid,process+offset,&link,8,&read,0)
        &&read==8&&link&&(link&UINT64_C(0xffff800000000007))==UINT64_C(0xffff800000000000)){
        const auto next=link-offset;
        if(next!=process)return next==head?0:next;
    }
    return head;
}
}
