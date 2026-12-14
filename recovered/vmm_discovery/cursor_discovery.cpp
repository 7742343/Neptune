#include "cursor_discovery.hpp"
#include <cstring>

namespace neptune::vmm_discovery {
namespace {
template<class T>T load(const void* p){T value;std::memcpy(&value,p,sizeof(value));return value;}
const char* const modules[]={"win32kbase.sys","win32kfull.sys"};
const std::uint8_t* find_pattern(const std::uint8_t* data,std::uint32_t size,const CursorPattern& p){
    if(size<p.length)return nullptr;
    unsigned anchor=0;while(((p.mask>>anchor)&1)==0)++anchor;
    const auto* cursor=data+anchor;const auto* end=data+size-p.length+anchor;
    while(cursor<=end){
        const auto* hit=static_cast<const std::uint8_t*>(std::memchr(cursor,p.bytes[anchor],static_cast<std::size_t>(end-cursor)+1));
        if(!hit)return nullptr;
        const auto* start=hit-anchor;bool matches=true;
        for(unsigned i=0;i<p.length;++i)if(((p.mask>>i)&1)&&start[i]!=p.bytes[i]){matches=false;break;}
        if(matches)return start;
        cursor=hit+1;
    }
    return nullptr;
}
void report(CursorState& state,const CursorEnvironment& env,unsigned module,std::uint32_t offset,bool relative,bool indirect){
    const auto timestamp=state.unknown_timestamp[module];
    if(!timestamp)return;
    if(timestamp!=state.reported_timestamp[module]){
        state.reported_timestamp[module]=timestamp;
        env.log_cursor(env.calls.context,modules[module],timestamp,offset,relative,indirect,state.build);
    }
    state.unknown_timestamp[module]=0;
}
std::uint64_t preset(CursorState& state,const KeyboardEnvironment& env){
    void* map=nullptr;std::uint64_t result=0;std::uint8_t relative=0,indirect=0;std::uint32_t unknown=0;
    unsigned module=0;std::uint32_t offset=0;
    bool found=env.module(env.memory.handle,env.memory.pid,modules[0],&map,0)!=0;
    if(found){
        offset=module_preset_offset(env.memory,load<std::uint64_t>(map),cursor_base_presets,549,relative,indirect,unknown);
        if(!offset){state.unknown_timestamp[0]=unknown;env.free_map(map);map=nullptr;found=false;}
    }
    if(!found){
        module=1;found=env.module(env.memory.handle,env.memory.pid,modules[1],&map,0)!=0;
        if(found){
            offset=module_preset_offset(env.memory,load<std::uint64_t>(map),cursor_full_presets,613,relative,indirect,unknown);
            if(!offset)state.unknown_timestamp[1]=unknown;
        }
    }
    if(found&&offset){
        if(relative){if(state.session_base)result=state.session_base+static_cast<std::int32_t>(offset);}
        else if(module==0||!indirect)result=load<std::uint64_t>(map)+offset;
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
        if(std::strcmp(load<const char*>(entry+(imports?8:0x18)),"gptCursorAsync")==0){result=load<std::uint64_t>(entry);break;}
    }
    env.free_map(map);return result;
}
std::uint64_t scan_module(CursorState& state,const CursorEnvironment& environment,unsigned module,bool session){
    const auto& env=environment.calls;
    void* map=nullptr;std::uint8_t* data=nullptr;std::uint64_t result=0;
    if(env.module(env.memory.handle,env.memory.pid,modules[module],&map,0)){
        const auto base=load<std::uint64_t>(map);
        const auto size=load<std::uint32_t>(static_cast<const std::uint8_t*>(map)+0x10);
        data=static_cast<std::uint8_t*>(env.allocate(env.context,size));
        if(env.memory.read(env.memory.handle,env.memory.pid,base,data,size,nullptr,0)){
            const std::uint8_t* match=nullptr;unsigned selected=0;
            if(session){
                const auto* patterns=module?session_cursor_full_patterns:session_cursor_base_patterns;
                for(unsigned i=0;i<(module?9u:5u)&&!match;++i){match=find_pattern(data,size,patterns[i]);selected=i;}
                if(match){
                    constexpr unsigned fields[]={3,3,25,25,3};
                    const auto offset=load<std::int32_t>(match+(module?3:fields[selected]));
                    report(state,environment,module,static_cast<std::uint32_t>(offset),true,false);
                    result=state.session_base+offset;
                }
            }else if(module==0){
                for(unsigned i=0;i<13&&!match;++i){match=find_pattern(data,size,legacy_cursor_patterns[i]);selected=i;}
                if(match){
                    constexpr unsigned fields[]={3,3,3,3,3,13,13,21,13,14,14,14,23};
                    const auto field=fields[selected];
                    result=base+static_cast<std::uint64_t>(match-data)+field+4+load<std::int32_t>(match+field);
                    report(state,environment,0,static_cast<std::uint32_t>(result-base),false,false);
                }
            }else{
                if(static_cast<std::uint32_t>(state.build)-0x3ad7u<0x2b1du){
                    for(unsigned i=13;i<28&&!match;++i){match=find_pattern(data,size,legacy_cursor_patterns[i]);selected=i;}
                }
                if(!match&&static_cast<std::uint32_t>(state.build)-0x2800u<0x103au){
                    for(unsigned i=28;i<31&&!match;++i){match=find_pattern(data,size,legacy_cursor_patterns[i]);selected=i;}
                }
                if(match){
                    constexpr unsigned fields[]={3,11,7,24,22,23,26,3,3,3,3,3,3,3,3,3,24,7};
                    const auto field=fields[selected-13];
                    const auto* target=match+field+4+load<std::int32_t>(match+field);
                    if(selected<28){
                        // E79E0 receives the original low absolute address here,
                        // unlike the RVA used by the other legacy reporting paths.
                        report(state,environment,1,static_cast<std::uint32_t>(base+(target-data)),false,true);
                        result=load<std::uint64_t>(target);
                    }else{
                        result=base+static_cast<std::uint64_t>(target-data);
                        report(state,environment,1,static_cast<std::uint32_t>(result-base),false,false);
                    }
                }
            }
        }
    }
    if(map)env.free_map(map);
    if(data)env.release(env.context,data);
    return result;
}
}
bool discover_cursor_position(std::uint64_t& output,CursorState& state,const CursorEnvironment& env){
    using recovered::RegistryArea;
    if(state.cache_enabled&&recovered::read_binary_setting_inferred(env.calls.registry,RegistryArea::neptune,"DMAPhysicalCursorPos",&output,8,true))return true;
    auto result=preset(state,env.calls);
    if(!result&&state.build>=0x3ad7&&state.build<0x65f4){
        result=symbol(env.calls,false);if(!result)result=symbol(env.calls,true);
        if(!result)result=scan_module(state,env,0,false);
    }
    if(!result&&static_cast<std::uint32_t>(state.build)-0x2800u<0x3df4u)result=scan_module(state,env,1,false);
    if(!result&&state.build>=0x65f4&&state.session_base){
        const unsigned first=(state.features&0x4000)?1:0;
        result=scan_module(state,env,first,true);
        if(!result)result=scan_module(state,env,first^1u,true);
    }
    if(!result)return false;
    output=result;
    recovered::write_binary_setting_inferred(env.calls.registry,RegistryArea::neptune,"DMAPhysicalCursorPos",&output,8);
    return true;
}
}
