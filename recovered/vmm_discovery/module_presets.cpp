#include "module_presets.hpp"
#include <array>
#include <cstring>

namespace neptune::vmm_discovery {
namespace {
template<class T>T load(const std::uint8_t* p){T result;std::memcpy(&result,p,sizeof(result));return result;}
}
std::uint32_t module_preset_offset(const Memory& memory,std::uint64_t base,
    const ModulePreset* table,std::uint32_t count,std::uint8_t& relative,
    std::uint8_t& flag9,std::uint32_t& unknown){
    unknown=0;relative=0;flag9=0;
    std::array<std::uint8_t,1024> header;
    if(!memory.read(memory.handle,memory.pid,base,header.data(),1024,nullptr,0))return 0;
    const auto pe=load<std::uint32_t>(header.data()+0x3c);
    if(pe>=0x3f5||load<std::uint32_t>(header.data()+pe)!=0x4550)return 0;
    const auto timestamp=load<std::uint32_t>(header.data()+pe+8);
    for(std::uint32_t i=0;i<count;++i){
        if(table[i].timestamp==timestamp){
            relative=table[i].session_relative;flag9=table[i].flag9;
            return table[i].offset;
        }
    }
    unknown=timestamp;
    return 0;
}
bool process_matches_eprocess(memory::Handle handle,std::uint32_t pid,
    std::uint64_t expected,ProcessInformation information){
    alignas(8) std::array<std::uint8_t,448> buffer;
    const std::uint64_t magic=UINT64_C(0xc0ffee663df9301e);
    const std::uint16_t version=7;
    std::memcpy(buffer.data(),&magic,sizeof(magic));
    std::memcpy(buffer.data()+8,&version,sizeof(version));
    std::uint64_t size=buffer.size();
    return information(handle,pid,buffer.data(),&size)!=0
        &&load<std::uint64_t>(buffer.data()+0x88)==expected;
}
}
