#include "device_connection.hpp"
namespace neptune::devices {
namespace {
void widen(const std::uint8_t* in,char16_t* out){
    for(;;){
        const auto byte=*in;
        if(byte>=0x80){in+=2;continue;}
        if(byte==0){*out=0;return;}
        if(static_cast<std::uint8_t>(byte-0x20)<0x5f)*out++=byte;
        ++in;
    }
}
void narrow(const char16_t* in,std::uint8_t* out){
    for(;;){
        const auto value=*in++;
        if(value&0xff00)continue;
        if(value==0){*out=0;return;}
        if(static_cast<std::uint16_t>(value-0x20)<0x5f)*out++=static_cast<std::uint8_t>(value);
    }
}
}
void fields_from_saved(ConnectionSettings& c){
    widen(c.saved.data()+2,c.fields.ip.data());widen(c.saved.data()+18,c.fields.port.data());widen(c.saved.data()+24,c.fields.uuid.data());
}
void saved_from_fields(ConnectionSettings& c){
    narrow(c.fields.ip.data(),c.saved.data()+2);narrow(c.fields.port.data(),c.saved.data()+18);narrow(c.fields.uuid.data(),c.saved.data()+24);
}
void request_connection(Runtime& r,ConnectionSettings& c,const Environment& env,const ConnectionEnvironment& io){
    if(r.testing_lock.fetch_or(1)&1)return;
    disconnect(r,env);
    const auto initial=c.first_load;
    if(initial){
        c.first_load=0;
        if(!io.read_setting(io.user,"kmboxnet_data",c.saved.data(),33,true)){
            c.saved[0]=0;c.saved[2]=0;c.saved[18]=0;c.saved[24]=0;
        }
        fields_from_saved(c);
    }else saved_from_fields(c);
    const auto handle=io.launch_connect(io.user,initial);
    env.close_handle(reinterpret_cast<HANDLE>(handle));
}
}
