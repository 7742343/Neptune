#pragma once
#include "initialization.hpp"
#include "process_session.hpp"
#include <array>
#include <cstring>

namespace neptune::vmm_discovery::detail {
inline std::int32_t signed_word(std::uint32_t word){
    std::int32_t value;std::memcpy(&value,&word,4);return value;
}
// A single control flow shared by the native implementation and the isolated
// parent-control probe. Stages is compile-time, never a production callback.
template<class Stages>
std::int32_t initialize_flow(InitializationView v,InitializationState& s,
                            const InitializationEnvironment& e,Stages& stages){
    const auto memory=[&](){return Memory{v.handle,v.pid,e.discovery.memory.read};};
    v.pid=4;
    const auto shared_result=stages.shared();
    if(shared_result)return signed_word(0u-100u*static_cast<std::uint32_t>(shared_result)-1u);
    char startup_date[64];stages.date(s.shared.startup_time,startup_date);
    if(!configure_kernel_offsets(s.offsets,signed_word(s.shared.build)))return -2;
    alignas(8) std::array<std::uint8_t,448> information;
    const std::uint64_t magic=UINT64_C(0xc0ffee663df9301e);
    const std::uint16_t version=7;
    std::memcpy(information.data(),&magic,8);std::memcpy(information.data()+8,&version,2);
    std::uint64_t bytes=information.size();
    if(!e.information(v.handle,4,information.data(),&bytes))return -3;
    std::memcpy(&s.system_head,information.data()+0x88,8);
    char name[16];s.process_counter=0;
    for(auto process=s.system_head;process;process=next_process(process,s.process_counter,s.system_head,s.offsets,memory())){
        if(read_field_35c(process,s.offsets,memory())!=0x103u)continue;
        read_process_name(process,name,s.offsets,memory());
        if(std::strcmp(v.process_name,name)==0){
            const auto self=e.current_pid();
            if(read_aligned_field_374(process,s.offsets,memory())==self)return -4;
        }
    }
    std::uint64_t candidate=0;
    for(unsigned attempt=0;attempt<5;++attempt){
        s.process_counter=0;
        for(auto process=s.system_head;process;process=next_process(process,s.process_counter,s.system_head,s.offsets,memory())){
            if(read_field_35c(process,s.offsets,memory())!=0x103u)continue;
            read_process_name(process,name,s.offsets,memory());
            if(std::strcmp(name,"winlogon.exe")!=0)continue;
            v.pid=static_cast<std::uint32_t>(read_aligned_field_374(process,s.offsets,memory()));
            if(v.pid){candidate=process;break;}
        }
        if(candidate)break;
        if(attempt!=4)e.sleep(1000);
    }
    if(!candidate)return -5;
    if(!process_matches_eprocess(v.handle,v.pid,candidate,e.information)){
        auto refresh=e.refresh;refresh.vmm=v.handle;
        memory::refresh(refresh,UINT64_C(0x2001040000000000));
        if(!process_matches_eprocess(v.handle,v.pid,candidate,e.information))return -6;
    }
    v.pid+=0x80000000u;
    using recovered::RegistryArea;
    const auto& registry=e.discovery.registry;
    std::uint32_t cached_pid;
    s.cache_enabled=s.shared.cache_valid
        &&recovered::read_binary_setting_inferred(registry,RegistryArea::neptune,"DMAwinlogon",&cached_pid,4,true)
        &&cached_pid==v.pid;
    if(signed_word(s.shared.build)>=0x585d){
        s.session_id=read_session_id(candidate,s.offsets,memory());
        if(s.session_id==UINT32_MAX)return -7;
        if(!stages.session())return -8;
    }else s.session_base=0;
    if(!stages.keyboard())return -9;
    if(!stages.cursor())return -10;
    if(!stages.display())return -11;
    if(!stages.scatter())return -12;
    bool valid_rectangle=false;
    for(unsigned attempt=0;attempt<10;++attempt){
        if(!stages.rectangle())return -13;
        if(v.rectangle.right&&v.rectangle.bottom){valid_rectangle=true;break;}
    }
    if(!valid_rectangle)return -14;
    recovered::write_binary_setting_inferred(registry,RegistryArea::neptune,"DMASystemStartUpTime",&s.shared.startup_time,8);
    recovered::write_binary_setting_inferred(registry,RegistryArea::neptune,"DMABootId",&s.shared.boot_id,4);
    recovered::write_binary_setting_inferred(registry,RegistryArea::neptune,"DMAwinlogon",&v.pid,4);
    v.ready=1;
    return 0;
}
}
