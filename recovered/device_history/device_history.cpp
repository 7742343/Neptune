#include "device_history.hpp"
#include <cstdlib>
#include <cstring>
namespace neptune::devices::history {
std::uint8_t ipv4(const char* text){
    if(!text||!*text)return 0;
    unsigned dots=0,length=0,number=0;bool zero=false;
    for(;*text;++text){const auto ch=static_cast<std::uint8_t>(*text);
        if(ch=='.'){if(!length||dots>2||(length>1&&zero)||number>255)return 0;++dots;length=number=0;zero=false;}
        else{if(static_cast<std::uint8_t>(ch-'0')>9||++length>3)return 0;if(length==1)zero=ch=='0';number=number*10+ch-'0';if(number>255)return 0;}
    }
    return dots==3&&length&&!(length>1&&zero);
}
std::uint8_t port(const char* text){
    if(!text||!*text)return 0;
    unsigned number=0,length=0;
    for(const auto* p=text;*p;++p){const auto ch=static_cast<std::uint8_t>(*p);if(static_cast<std::uint8_t>(ch-'0')>9||number>6553||(number==6553&&ch>'5'))return 0;number=number*10+ch-'0';if(++length>5)return 0;}
    return number>=1&&(length==1||*text!='0');
}
int compare_serial_names(const void* left,const void* right){const auto a=std::atoi(static_cast<const char*>(left)+7),b=std::atoi(static_cast<const char*>(right)+7);return (a>b)-(a<b);}
bool try_endpoint(ConnectionSettings& settings,const Io& io,const char* history_key,const char* ip,const char* service,const char* credential,Scratch& scratch){
    if(ipv4(ip)&&port(service)&&io.connect(io.user,ip,service,credential)>=0){
        scratch.pending_write[0]=1;scratch.pending_write[1]=0;
        std::strcpy(reinterpret_cast<char*>(scratch.pending_write.data()+2),ip);
        std::strcpy(reinterpret_cast<char*>(scratch.pending_write.data()+18),service);
        std::strcpy(reinterpret_cast<char*>(scratch.pending_write.data()+24),credential);
        io.write(io.user,history_key,scratch.pending_write.data(),33);return true;
    }
    if(!io.read(io.user,history_key,scratch.from_registry.data(),33,true)||!scratch.from_registry[0])return false;
    const auto* old_ip=reinterpret_cast<const char*>(scratch.from_registry.data()+2);
    const auto* old_port=reinterpret_cast<const char*>(scratch.from_registry.data()+18);
    const auto* old_credential=reinterpret_cast<const char*>(scratch.from_registry.data()+24);
    if(!ipv4(old_ip))return false;
    if(!std::strcmp(old_ip,ip)&&!std::strcmp(old_port,service)&&!std::strcmp(old_credential,credential))return false;
    if(io.connect(io.user,old_ip,old_port,old_credential)<0)return false;
    std::strcpy(reinterpret_cast<char*>(settings.saved.data()+2),old_ip);
    std::strcpy(reinterpret_cast<char*>(settings.saved.data()+18),old_port);
    std::strcpy(reinterpret_cast<char*>(settings.saved.data()+24),old_credential);
    fields_from_saved(settings);return true;
}
}
