#include "keyboard_discovery.hpp"
#include "keyboard_patterns.hpp"
#include <cstring>

namespace neptune::vmm_discovery {
namespace {
template<class T>T load(const void* p){T value;std::memcpy(&value,p,sizeof(value));return value;}
const char* const modules[]={"win32kbase.sys","win32kfull.sys"};
void report(KeyboardState& state,const KeyboardEnvironment& env,unsigned module,std::uint32_t offset,bool relative){
    const auto timestamp=state.unknown_timestamp[module];
    if(!timestamp)return;
    if(state.reported_timestamp[module]!=timestamp){
        state.reported_timestamp[module]=timestamp;
        env.log_preset(env.context,modules[module],timestamp,offset,relative,state.build);
    }
    state.unknown_timestamp[module]=0;
}
std::uint64_t preset(KeyboardState& state,const KeyboardEnvironment& env){
    void* map=nullptr;std::uint64_t result=0;std::uint8_t relative=0,flag9=0;std::uint32_t unknown=0;
    unsigned module=0;
    bool found=env.module(env.memory.handle,env.memory.pid,modules[0],&map,0)!=0;
    std::uint32_t offset=0;
    if(found){
        offset=module_preset_offset(env.memory,load<std::uint64_t>(map),win32kbase_presets,754,relative,flag9,unknown);
        if(!offset){state.unknown_timestamp[0]=unknown;env.free_map(map);map=nullptr;found=false;}
    }
    if(!found){
        module=1;found=env.module(env.memory.handle,env.memory.pid,modules[1],&map,0)!=0;
        if(found){
            offset=module_preset_offset(env.memory,load<std::uint64_t>(map),win32kfull_presets,613,relative,flag9,unknown);
            if(!offset)state.unknown_timestamp[1]=unknown;
        }
    }
    if(found&&offset){
        if(relative){
            if(state.session_base)result=state.session_base+static_cast<std::int32_t>(offset);
        }else if(module==0)result=load<std::uint64_t>(map)+offset;
        else if(!env.memory.read(env.memory.handle,env.memory.pid,load<std::uint64_t>(map)+offset,&result,8,nullptr,0))result=0;
    }
    if(map)env.free_map(map);
    return result;
}
std::uint64_t symbol(const KeyboardEnvironment& env,bool imports){
    void* map=nullptr;std::uint64_t result=0;
    const auto api=imports?env.imports:env.exports;
    if(!api(env.memory.handle,env.memory.pid,modules[imports?1:0],&map))return 0;
    const auto* bytes=static_cast<const std::uint8_t*>(map);
    const auto count=load<std::uint32_t>(bytes+(imports?0x2c:0x44));
    for(std::uint32_t i=0;i<count;++i){
        const auto* entry=bytes+(imports?0x30:0x48)+i*(imports?0x38u:0x28u);
        if(std::strcmp(load<const char*>(entry+(imports?8:0x18)),"gafAsyncKeyState")==0){
            result=load<std::uint64_t>(entry);break;
        }
    }
    env.free_map(map);return result;
}
std::uint64_t scan_module(KeyboardState& state,const KeyboardEnvironment& env,unsigned module,bool session){
    void* map=nullptr;std::uint8_t* data=nullptr;std::uint64_t result=0;
    if(env.module(env.memory.handle,env.memory.pid,modules[module],&map,0)){
        const auto base=load<std::uint64_t>(map);
        const auto size=load<std::uint32_t>(static_cast<const std::uint8_t*>(map)+0x10);
        data=static_cast<std::uint8_t*>(env.allocate(env.context,size));
        if(env.memory.read(env.memory.handle,env.memory.pid,base,data,size,nullptr,0)){
            const std::uint8_t* match=nullptr;unsigned selected=0;
            if(session){
                const auto* patterns=module?session_full_patterns:session_base_patterns;
                for(unsigned i=0;i<(module?9u:15u)&&!match;++i){match=find_keyboard_pattern(data,size,patterns[i]);selected=i;}
                if(match){
                    constexpr unsigned base_offsets[]={4,4,4,4,4,7,7,7,7,30,15,16,6,6,17};
                    constexpr unsigned full_offsets[]={2,28,26,8,31,27,28,25,3};
                    const auto offset=load<std::int32_t>(match+(module?full_offsets[selected]:base_offsets[selected]));
                    report(state,env,module,static_cast<std::uint32_t>(offset),true);
                    result=state.session_base+offset;
                }
            }else if(module==0){
                for(unsigned i=0;i<13&&!match;++i){
                    const bool applicable=i<2?state.build>=0x47ba:i<5?(state.build>=0x3ad7&&state.build<=0x4563)
                        :i<12?state.build>=0x3ad7:static_cast<std::uint32_t>(state.build)-0x2800u<0x103au;
                    if(applicable){match=find_keyboard_pattern(data,size,legacy_keyboard_patterns[i]);selected=i;}
                }
                if(match){
                    constexpr unsigned offsets[]={3,3,34,30,31,6,3,3,3,3,3,3,3};
                    const auto field=offsets[selected];const auto displacement=load<std::int32_t>(match+field);
                    result=base+displacement;
                    if(selected<2||selected>4)result+=static_cast<std::uint64_t>(match-data)+field+4;
                    report(state,env,0,static_cast<std::uint32_t>(result-base),false);
                }
            }else{
                if(state.build<0x383a){
                    for(unsigned i=28;i<30&&!match;++i){match=find_keyboard_pattern(data,size,legacy_keyboard_patterns[i]);selected=i;}
                }
                for(unsigned i=13;i<28&&!match;++i){match=find_keyboard_pattern(data,size,legacy_keyboard_patterns[i]);selected=i;}
                if(match){
                    constexpr unsigned offsets[]={3,5,5,39,8,38,13,13,11,11,36,35,38,37,35,3,3};
                    const auto field=offsets[selected-13];const auto displacement=load<std::int32_t>(match+field);
                    const auto* target=match+field+displacement+4;
                    result=load<std::uint64_t>(target);
                    report(state,env,1,static_cast<std::uint32_t>(target-data),false);
                }
            }
        }
    }
    if(map)env.free_map(map);
    if(data)env.release(env.context,data);
    return result;
}
}
const std::uint8_t* find_keyboard_pattern(const std::uint8_t* data,std::uint32_t size,const KeyboardPattern& pattern){
    if(size<pattern.length)return nullptr;
    // The original address-dependent XOR pairs cancel. Its nibble permutation
    // and rotations are bijective; inversion yields these exact bytes/masks.
    // 5EB7D0 is initialized to zero and has no observed in-image writer.
    unsigned anchor=0;while(((pattern.mask>>anchor)&1)==0)++anchor;
    const auto* cursor=data+anchor;const auto* end=data+size-pattern.length+anchor;
    while(cursor<=end){
        const auto* found=static_cast<const std::uint8_t*>(std::memchr(cursor,pattern.bytes[anchor],static_cast<std::size_t>(end-cursor)+1));
        if(!found)return nullptr;
        const auto* start=found-anchor;bool matches=true;
        for(unsigned i=0;i<pattern.length;++i){if(((pattern.mask>>i)&1)&&start[i]!=pattern.bytes[i]){matches=false;break;}}
        if(matches)return start;
        cursor=found+1;
    }
    return nullptr;
}
bool discover_keyboard_bitmap(std::uint64_t& output,KeyboardState& state,const KeyboardEnvironment& env){
    using recovered::RegistryArea;
    if(state.cache_enabled&&recovered::read_binary_setting_inferred(env.registry,RegistryArea::neptune,"DMAKeyStateBitmap",&output,8,true))return true;
    auto result=preset(state,env);
    if(!result&&state.build>=0x2800&&state.build<0x585d){
        result=symbol(env,false);if(!result)result=symbol(env,true);
        if(!result)result=scan_module(state,env,0,false);
        if(!result)result=scan_module(state,env,1,false);
    }
    if(!result&&state.build>=0x585d&&state.session_base){
        const unsigned first=(state.features&0x2000)?1:0;
        result=scan_module(state,env,first,true);
        if(!result)result=scan_module(state,env,first^1u,true);
    }
    if(!result)return false;
    output=result;
    recovered::write_binary_setting_inferred(env.registry,RegistryArea::neptune,"DMAKeyStateBitmap",&output,8);
    return true;
}
}
