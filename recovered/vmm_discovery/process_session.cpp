#include "process_session.hpp"
namespace neptune::vmm_discovery {
std::uint32_t read_session_flags(std::uint64_t process,const KernelOffsets& offsets,const Memory& memory){
    std::uint32_t value,count;
    const auto offset=offsets.fields[6];
    if(!offset||!memory.read(memory.handle,memory.pid,process+offset,&value,4,&count,0)||count!=4)
        return UINT32_MAX;
    return value;
}
std::uint32_t read_session_id(std::uint64_t process,const KernelOffsets& offsets,const Memory& memory){
    std::uint32_t value=UINT32_MAX,count;std::uint64_t pointer;
    if(memory.read(memory.handle,memory.pid,process+offsets.fields[4],&pointer,8,&count,0)&&count==8&&pointer){
        const auto flags=read_session_flags(process,offsets,memory);
        if(flags==UINT32_MAX||(flags&0x1000u)==0)
            memory.read(memory.handle,memory.pid,pointer+8,&value,4,&count,0);
    }
    return value;
}
}
