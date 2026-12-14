#include "target_image.hpp"
#include <cstring>
#include <stdexcept>

namespace neptune::target_image {
namespace {
template<class T>T load(const std::uint8_t* address) noexcept {
    T value;std::memcpy(&value,address,sizeof(value));return value;
}
}
bool valid_header(const std::uint8_t* page) noexcept {
    if(load<std::uint16_t>(page)!=0x5a4du)return false;
    const auto offset=load<std::int32_t>(page+0x3c);
    if(static_cast<std::uint64_t>(static_cast<std::int64_t>(offset))>=0xef8u)return false;
    const auto nt=page+offset;
    if(load<std::uint32_t>(nt)!=0x4550u)return false;
    return std::uint32_t(load<std::uint32_t>(nt+0x50)-0x1000u)<=0x7ffff000u;
}
std::int32_t discover(State& out,const vmm_discovery::Memory& memory,std::uint64_t base,std::uint8_t* page){
    std::uint32_t count;
    if(!memory.read(memory.handle,memory.pid,base,page,4096,&count,0))return -1;
    if(count!=4096)return -2;
    if(!valid_header(page))return -3;
    const auto nt=page+load<std::int32_t>(page+0x3c);
    out.timestamp=load<std::uint32_t>(nt+8);
    const auto sections=nt+24+load<std::uint16_t>(nt+20);
    for(std::uint32_t i=0;i<load<std::uint16_t>(nt+6);++i){
        const auto section=sections+40*i;
        if(std::memcmp(section,".text",6)==0){
            out.text_rva=load<std::uint32_t>(section+12);
            out.text_size=load<std::uint32_t>(section+8);
            out.text_limit=base+out.text_rva+out.text_size-31u;
        }else if(std::memcmp(section,".data",6)==0){
            out.data_rva=load<std::uint32_t>(section+12);
            out.data_size=load<std::uint32_t>(section+8);
            out.data_limit=base+out.data_rva+out.data_size-8u;
        }
    }
    // The original tests the persistent output slots, not local found flags.
    // Absent sections retain old values; duplicate sections use the last row.
    if(!out.text_rva||out.text_size<0x1000u)return -4;
    if(!out.data_rva||out.data_size<0x1000u)return -5;
    return 0;
}
std::int32_t SelectedImage::inspect(vmm_discovery::Read read){
    if(!handle_||!read||!target_.pid||!target_.eprocess||!target_.creation_time||!target_.image_base)
        throw std::logic_error("selected target instance and actual image reader required");
    return discover(state,{handle_,target_.pid,read},target_.image_base,page.data());
}
}
