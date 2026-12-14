#include "radar_settings.hpp"
#include "../startup_flow/startup_flow.hpp"
#include <cstring>

namespace neptune::startup_local {
namespace {
template<std::size_t N>void widen(const std::array<char,N>& from,std::array<char16_t,N>& to){
    std::size_t source=0,dest=0;
    while(source<N&&from[source]){
        const auto byte=static_cast<unsigned char>(from[source]);
        if(byte>=0x80){source+=2;continue;}
        if(byte>=0x20&&byte<=0x7e)to[dest++]=byte;
        ++source;
    }
    to[dest]=0;
}
}
void restore_radar_settings(web_radar::State& state,const recovered::StartupEnvironment& registry){
    using recovered::RegistryArea;
    InterlockedOr64(&state.operation,1);
    if(!recovered::read_binary_setting_inferred(registry,RegistryArea::neptune,"radar_data_v2",
        &state.saved,sizeof(state.saved),true)){
        recovered::RadarV1Bytes old;
        if(recovered::read_binary_setting_inferred(registry,RegistryArea::neptune,"radar_data",old.data(),old.size(),true)){
            recovered::RadarV2Bytes bytes;std::memcpy(bytes.data(),&state.saved,sizeof(state.saved));
            recovered::migrate_radar_v1_to_v2_before_store_inferred(old,bytes);
            std::memcpy(&state.saved,bytes.data(),sizeof(state.saved));
            if(recovered::write_binary_setting_inferred(registry,RegistryArea::neptune,"radar_data_v2",
                &state.saved,sizeof(state.saved)))
                registry.delete_value(registry.context,RegistryArea::neptune,"radar_data");
        }else{
            state.saved.enabled=0;
            std::memcpy(state.saved.address.data(),"127.0.0.1",10);
            std::memcpy(state.saved.port.data(),"7891",5);
        }
    }
    state.saved.address.back()=0;state.saved.port.back()=0;
    widen(state.saved.address,state.address);widen(state.saved.port,state.port);
}
}
