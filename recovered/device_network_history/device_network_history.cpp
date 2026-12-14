#include "device_network_history.hpp"
#include "../device_movement/device_labels.hpp"
#include <algorithm>
#include <cstring>
#include <string>
namespace neptune::devices::network_history {
namespace {
std::string history_key(std::uint16_t status){return std::string("kmbox_history_")+labels::device_names[status&255];}
std::string endpoint_key(const char* ip,const char* port,const char* uuid){
    return std::string(ip,std::min<std::size_t>(std::strlen(ip),15))+":"+
           std::string(port,std::min<std::size_t>(std::strlen(port),5))+":"+
           std::string(uuid,std::min<std::size_t>(std::strlen(uuid),8));
}
}
bool try_endpoints(ConnectionSettings& settings,const history::Io& io,const std::uint16_t& current_status,const char* ip,const char* port,const char* uuid,Scratch& scratch){
    if(history::ipv4(ip)&&history::port(port)&&io.connect(io.user,ip,port,uuid)>=0){
        const auto key=history_key(current_status);scratch.record[0]=1;scratch.record[1]=0;
        std::strcpy(reinterpret_cast<char*>(scratch.record.data()+2),ip);std::strcpy(reinterpret_cast<char*>(scratch.record.data()+18),port);std::strcpy(reinterpret_cast<char*>(scratch.record.data()+24),uuid);
        io.write(io.user,key.c_str(),scratch.record.data(),33);return true;
    }
    std::array<std::string,7> attempted;attempted[0]=endpoint_key(ip,port,uuid);std::size_t count=1;
    // Original table 11EAA0 contains exactly these six device type indices.
    for(const std::uint8_t type:{1,2,3,4,5,6}){
        const auto key=history_key(type);
        if(!io.read(io.user,key.c_str(),scratch.record.data(),33,true)||!scratch.record[0])continue;
        const auto* previous_ip=reinterpret_cast<const char*>(scratch.record.data()+2);const auto* previous_port=reinterpret_cast<const char*>(scratch.record.data()+18);const auto* previous_uuid=reinterpret_cast<const char*>(scratch.record.data()+24);
        if(!history::ipv4(previous_ip))continue;
        const auto identity=endpoint_key(previous_ip,previous_port,previous_uuid);bool duplicate=false;
        for(std::size_t i=0;i<count;++i)if(attempted[i]==identity){duplicate=true;break;}
        if(duplicate)continue;
        if(count<7)attempted[count++]=identity;
        if(io.connect(io.user,previous_ip,previous_port,previous_uuid)<0)continue;
        std::strcpy(reinterpret_cast<char*>(settings.saved.data()+2),previous_ip);std::strcpy(reinterpret_cast<char*>(settings.saved.data()+18),previous_port);std::strcpy(reinterpret_cast<char*>(settings.saved.data()+24),previous_uuid);fields_from_saved(settings);
        const auto destination=history_key(current_status);scratch.record[1]=0;
        io.write(io.user,destination.c_str(),scratch.record.data(),33);return true;
    }
    return false;
}
}
