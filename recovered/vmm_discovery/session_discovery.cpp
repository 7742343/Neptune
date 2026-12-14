#include "session_discovery.hpp"
#include "keyboard_patterns.hpp"
#include <cstring>

namespace neptune::vmm_discovery {
namespace {
template<class T>T load(const void* p){T value;std::memcpy(&value,p,sizeof(value));return value;}
// Literal signatures decoded from E6158; never executed as machine code.
const KeyboardPattern patterns[]={
    {19,UINT64_C(0x7ff87),{0x48,0x8d,0x0d,0,0,0,0,0x48,0x8b,0x04,0xc1,0xeb,0x0e,0x8d,0x48,0xff,0x48,0x8b,0x05}},
    {16,UINT64_C(0xff87),{0x48,0x8d,0x0d,0,0,0,0,0x48,0x8b,0x04,0xc1,0xc3,0xcc,0x48,0x8b,0x05}},
    {20,UINT64_C(0xfff87),{0x48,0x8b,0x05,0,0,0,0,0xff,0xc9,0x48,0x8b,0x04,0xc8,0xc3,0xcc,0x8b,0xc1,0x48,0x8d,0x0d}}
};
}
bool discover_user_session(std::uint64_t& output,std::uint32_t session_id,
    bool cache_enabled,const KeyboardEnvironment& env){
    using recovered::RegistryArea;
    constexpr const char* cache_name="DMAUserSessionState";
    if(cache_enabled&&recovered::read_binary_setting_inferred(
        env.registry,RegistryArea::neptune,cache_name,&output,8,true))return output!=0;
    std::uint64_t result=0;
    const char* const modules[]={"win32ksgd.sys","win32k.sys"};
    for(unsigned module=0;module<2;++module){
        void* map=nullptr;std::uint8_t* data=nullptr;const std::uint8_t* match=nullptr;
        unsigned selected=module==0?0:1;std::uint64_t direct=0,table=0;
        if(env.module(env.memory.handle,env.memory.pid,modules[module],&map,0)){
            const auto base=load<std::uint64_t>(map);
            const auto size=load<std::uint32_t>(static_cast<const std::uint8_t*>(map)+0x10);
            data=static_cast<std::uint8_t*>(env.allocate(env.context,size));
            if(env.memory.read(env.memory.handle,env.memory.pid,base,data,size,nullptr,0)){
                match=find_keyboard_pattern(data,size,patterns[selected]);
                if(!match&&module==1){selected=2;match=find_keyboard_pattern(data,size,patterns[selected]);}
                if(match){
                    constexpr unsigned direct_fields[]={3,3,20},table_fields[]={19,16,3};
                    const auto d=direct_fields[selected],t=table_fields[selected];
                    direct=load<std::uint64_t>(match+d+4+load<std::int32_t>(match+d));
                    table=load<std::uint64_t>(match+t+4+load<std::int32_t>(match+t));
                }
            }
        }
        if(map)env.free_map(map);
        if(data)env.release(env.context,data);
        if(!match)continue;
        if(session_id){
            const auto index=static_cast<std::int32_t>(session_id-1u);
            const auto address=table+static_cast<std::int64_t>(index)*8;
            if(!env.memory.read(env.memory.handle,env.memory.pid,address,&direct,8,nullptr,0))break;
        }
        // The original ignores this API result, consuming bytes actually written.
        // result starts at zero, including when the API fails without a write.
        env.memory.read(env.memory.handle,env.memory.pid,direct,&result,8,nullptr,0);
        break;
    }
    output=result;
    recovered::write_binary_setting_inferred(env.registry,RegistryArea::neptune,cache_name,&output,8);
    return output!=0;
}
}
