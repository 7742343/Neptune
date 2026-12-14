#include "process_identity.hpp"
#include <array>
#include <cstring>

namespace neptune::vmm_discovery {
ProcessIdentityStatus confirm_process_id(std::uint64_t process,const KernelOffsets& offsets,
    const Memory& memory,ProcessInformation information,std::uint32_t& pid){
    pid=0;
    if(!memory.read||!memory.handle||!information)return ProcessIdentityStatus::pid_unavailable;
    const auto value=read_aligned_field_374(process,offsets,memory);
    if(!value||value>0x7fffffffu)return ProcessIdentityStatus::pid_unavailable;
    alignas(8) std::array<std::uint8_t,448> data{};
    const std::uint64_t magic=0xc0ffee663df9301eull;const std::uint16_t version=7;
    std::memcpy(data.data(),&magic,8);std::memcpy(data.data()+8,&version,2);
    std::uint64_t size=data.size();
    if(!information(memory.handle,static_cast<std::uint32_t>(value),data.data(),&size))
        return ProcessIdentityStatus::information_failed;
    std::uint32_t actual_pid=0;std::uint64_t actual_process=0;
    std::memcpy(&actual_pid,data.data()+0x18,4);std::memcpy(&actual_process,data.data()+0x88,8);
    if(size<0x90||size>data.size()||actual_pid!=value||actual_process!=process)
        return ProcessIdentityStatus::instance_mismatch;
    pid=static_cast<std::uint32_t>(value);return ProcessIdentityStatus::ok;
}
}
