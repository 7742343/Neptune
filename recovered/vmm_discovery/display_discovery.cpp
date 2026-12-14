#include "display_discovery.hpp"
#include <cstring>

namespace neptune::vmm_discovery {
namespace {
template<class T>T load(const void* p){T value;std::memcpy(&value,p,sizeof(value));return value;}
template<class T>void save(void* p,T value){std::memcpy(p,&value,sizeof(value));}
const char* const modules[]={"win32kbase.sys","win32kfull.sys"};
const std::uint8_t* find_pattern(const std::uint8_t* data,std::uint32_t size,const DisplayPattern& p){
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
void report(DisplayState& state,const DisplayEnvironment& env,unsigned module,std::uint32_t offset,bool relative,bool indirect){
    const auto timestamp=state.unknown_timestamp[module];
    if(!timestamp)return;
    if(timestamp!=state.reported_timestamp[module]){
        state.reported_timestamp[module]=timestamp;
        env.log_display(env.calls.context,modules[module],timestamp,offset,relative,indirect,state.build);
    }
    state.unknown_timestamp[module]=0;
}
std::uint64_t preset(DisplayState& state,const KeyboardEnvironment& env){
    void* map=nullptr;std::uint64_t result=0;std::uint8_t relative=0,indirect=0;std::uint32_t unknown=0;
    unsigned module=0;std::uint32_t offset=0;
    bool found=env.module(env.memory.handle,env.memory.pid,modules[0],&map,0)!=0;
    if(found){
        offset=module_preset_offset(env.memory,load<std::uint64_t>(map),display_base_presets,754,relative,indirect,unknown);
        if(!offset){state.unknown_timestamp[0]=unknown;env.free_map(map);map=nullptr;found=false;}
    }
    if(!found){
        module=1;found=env.module(env.memory.handle,env.memory.pid,modules[1],&map,0)!=0;
        if(found){
            offset=module_preset_offset(env.memory,load<std::uint64_t>(map),display_full_presets,613,relative,indirect,unknown);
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
struct Symbols {std::uint64_t root=0,get_display=0,get_hdev=0;};
void find_symbols(const KeyboardEnvironment& env,bool imports,Symbols& symbols){
    void* map=nullptr;const auto api=imports?env.imports:env.exports;
    if(!api(env.memory.handle,env.memory.pid,modules[imports?1:0],&map))return;
    const auto* data=static_cast<const std::uint8_t*>(map);
    const auto count=load<std::uint32_t>(data+(imports?0x2c:0x44));
    for(std::uint32_t i=0;i<count;++i){
        const auto* entry=data+(imports?0x30:0x48)+i*(imports?0x38u:0x28u);
        const auto address=load<std::uint64_t>(entry);if(!address)continue;
        const auto* name=load<const char*>(entry+(imports?8:0x18));
        if(std::strcmp(name,"gpDispInfo")==0){symbols.root=address;break;}
        if(!symbols.get_display&&std::strcmp(name,"GetDispInfo")==0)symbols.get_display=address;
        else if(!symbols.get_hdev&&std::strcmp(name,"UserGetHDEV")==0)symbols.get_hdev=address;
    }
    env.free_map(map);
}
std::uint64_t scan_module(DisplayState& state,const DisplayEnvironment& environment,unsigned module,bool session){
    const auto& env=environment.calls;void* map=nullptr;std::uint8_t* data=nullptr;std::uint64_t result=0;
    if(env.module(env.memory.handle,env.memory.pid,modules[module],&map,0)){
        const auto base=load<std::uint64_t>(map);
        const auto size=load<std::uint32_t>(static_cast<const std::uint8_t*>(map)+0x10);
        data=static_cast<std::uint8_t*>(env.allocate(env.context,size));
        if(env.memory.read(env.memory.handle,env.memory.pid,base,data,size,nullptr,0)){
            const std::uint8_t* match=nullptr;unsigned selected=0;
            if(session){
                const auto* patterns=module?session_display_full_patterns:session_display_base_patterns;
                for(unsigned i=0;i<6&&!match;++i){match=find_pattern(data,size,patterns[i]);selected=i;}
                if(match){
                    constexpr unsigned base_fields[]={3,3,36,3,42,28},full_fields[]={28,3,3,3,6,3};
                    const auto offset=load<std::int32_t>(match+(module?full_fields[selected]:base_fields[selected]));
                    result=state.session_base+offset;
                    report(state,environment,module,static_cast<std::uint32_t>(offset),true,false);
                }
            }else{
                const unsigned first=module?19:0,end=module?33:19;
                for(unsigned i=first;i<end&&!match;++i){match=find_pattern(data,size,legacy_display_patterns[i]);selected=i;}
                if(match){
                    constexpr unsigned fields[]={3,3,3,3,3,3,3,3,3,26,25,34,23,28,27,25,21,21,30,17,16,19,3,3,3,3,3,18,16,12,12,14,12};
                    const auto field=fields[selected];
                    const auto* target=match+field+4+load<std::int32_t>(match+field);
                    if(module){
                        // Original full-module report uses low absolute address, not RVA.
                        report(state,environment,1,static_cast<std::uint32_t>(base+(target-data)),false,true);
                        result=load<std::uint64_t>(target);
                    }else{
                        result=base+static_cast<std::uint64_t>(target-data);
                        report(state,environment,0,static_cast<std::uint32_t>(result-base),false,false);
                    }
                }
            }
        }
    }
    if(map)env.free_map(map);
    if(data)env.release(env.context,data);
    return result;
}
bool read_exact(const Memory& mem,std::uint64_t address,void* out,std::uint32_t size){
    std::uint32_t count=0;
    return mem.read(mem.handle,mem.pid,address,out,size,&count,0)!=0&&count==size;
}
std::uint64_t decode_get_display(const Memory& mem,std::uint64_t address,std::uint64_t session){
    std::uint8_t data[12];
    if(!read_exact(mem,address,data,8))return 0;
    if(std::memcmp(data,display_rip_prefix,3)==0&&data[7]==0xc3)return address+7+load<std::int32_t>(data+3);
    if(std::memcmp(data,display_session_prefix,4)==0&&session&&read_exact(mem,address+0x10,data,12)&&
       std::memcmp(data,display_session_load,3)==0&&std::memcmp(data+7,display_session_return,5)==0)
        return session+load<std::int32_t>(data+3);
    return 0;
}
std::uint64_t decode_get_hdev(const Memory& mem,std::uint64_t address,std::uint64_t session){
    std::uint8_t data[16];
    if(!read_exact(mem,address,data,11))return 0;
    if(std::memcmp(data,display_rip_prefix,3)==0){
        if(std::memcmp(data+7,display_hdev_return,4)==0)return address+7+load<std::int32_t>(data+3);
        if(std::memcmp(data+7,display_hdev_load,3)==0){
            std::uint8_t last=0;
            if(!read_exact(mem,address+11,&last,1))return 0;
            if(last==0xc3)return address+7+load<std::int32_t>(data+3);
        }
    }
    if(std::memcmp(data,display_session_prefix,4)==0&&session&&read_exact(mem,address+0x10,data,16)&&
       std::memcmp(data,display_session_load,3)==0&&std::memcmp(data+7,display_hdev_load,3)==0&&
       std::memcmp(data+11,display_session_return,5)==0)return session+load<std::int32_t>(data+3);
    return 0;
}
}
bool discover_display(std::uint64_t& root,std::int32_t& first_offset,std::int32_t& optional_offset,
    std::int32_t& rectangle_offset,DisplayState& state,const DisplayEnvironment& env){
    using recovered::RegistryArea;
    const auto& registry=env.calls.registry;
    for(const auto* name:{"DMADispInfo","DMAoffsetPrimarayMonitor","DMAoffsetMonitorRectA","DMAoffsetMonitorRectB"})
        registry.delete_value(registry.context,RegistryArea::neptune,name);
    std::uint8_t cache[20];
    if(state.cache_enabled&&recovered::read_binary_setting_inferred(registry,RegistryArea::neptune,"DMADisplayData",cache,20,true)){
        root=load<std::uint64_t>(cache);first_offset=load<std::int32_t>(cache+8);
        optional_offset=load<std::int32_t>(cache+12);rectangle_offset=load<std::int32_t>(cache+16);return true;
    }
    auto result=preset(state,env.calls);
    if(!result){
        Symbols symbols;find_symbols(env.calls,false,symbols);
        if(!symbols.root)find_symbols(env.calls,true,symbols);
        result=symbols.root;
        if(!result&&state.build>0x27ff&&state.build<0x65f4)result=scan_module(state,env,0,false);
        if(!result&&static_cast<std::uint32_t>(state.build)-0x2800u<0x3df4u)result=scan_module(state,env,1,false);
        if(!result&&state.build>=0x65f4&&state.session_base){
            const unsigned first=(state.features&0x8000)?1:0;
            result=scan_module(state,env,first,true);
            if(!result)result=scan_module(state,env,first^1u,true);
        }
        if(!result&&symbols.get_display)result=decode_get_display(env.calls.memory,symbols.get_display,state.session_base);
        if(!result&&symbols.get_hdev)result=decode_get_hdev(env.calls.memory,symbols.get_hdev,state.session_base);
    }
    if(!result)return false;
    root=result;optional_offset=state.build<0x383a?0:0x28;rectangle_offset=0x1c;
    if(static_cast<std::uint32_t>(state.build)-0x2800u<0x17acu)first_offset=0x58;
    if(state.build>=0x42ee&&state.build<0x65f4)first_offset=0x60;
    if(state.build>=0x65f4)first_offset=0x68;
    save(cache,root);save(cache+8,first_offset);save(cache+12,optional_offset);save(cache+16,rectangle_offset);
    recovered::write_binary_setting_inferred(registry,RegistryArea::neptune,"DMADisplayData",cache,20);
    return true;
}
}
