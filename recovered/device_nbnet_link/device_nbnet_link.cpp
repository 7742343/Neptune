#include "device_nbnet_link.hpp"
#include "nbnet_labels.hpp"
#include <cstring>
namespace neptune::devices::nbnet_link {
namespace {
nbnet::Sender sender(Context& c){return {c.runtime.transport,c.exchange,c.clock,c.iv,c.send};}
std::int32_t check(void* p,std::uint8_t wait){auto& c=*static_cast<Context*>(p);return nbnet::check(c.protocol,c.runtime.transport,c.exchange,c.clock,wait,c.datagram);}
std::int32_t move(void* p,std::uint16_t x,std::uint16_t y){auto& c=*static_cast<Context*>(p);return nbnet::move(c.protocol,x,y,sender(c));}
std::int32_t left(void* p,std::uint8_t v){auto& c=*static_cast<Context*>(p);return nbnet::left(c.protocol,v,sender(c));}
std::int32_t lock_left(void* p,std::uint8_t v){auto& c=*static_cast<Context*>(p);return nbnet::lock_left(c.protocol,v,sender(c));}
std::int32_t right(void* p,std::uint8_t v){auto& c=*static_cast<Context*>(p);return nbnet::right(c.protocol,v,sender(c));}
std::int32_t wheel(void* p,std::uint16_t v){auto& c=*static_cast<Context*>(p);return nbnet::wheel(c.protocol,v,sender(c));}
std::int32_t again(void* p){return reconnect(*static_cast<Context*>(p));}
void close_socket(Context& c){if(c.runtime.transport.socket!=INVALID_SOCKET){c.environment.close_socket(c.runtime.transport.socket);c.runtime.transport.socket=INVALID_SOCKET;}}
void status(Context& c,std::uint16_t value){publish_status(c.runtime.status,value,0);}
void toast(Context& c,const char16_t* const* table){c.environment.toast(c.environment.user,table[c.runtime.current_language()],nullptr,0);}
}
bool uses_nbnet_dispatch(const Context& c){const auto& d=c.runtime.driver;return d.user==&c&&d.check==check&&d.move==move&&d.operation_c8==left&&d.operation_d0==lock_left&&d.right_button==right&&d.operation_e0==wheel&&d.reconnect==again;}
std::int32_t reconnect(Context& c){close_socket(c);return connect(c,c.saved_ip.data(),c.saved_port.data(),c.saved_password.data());}
std::int32_t connect(Context& c,const char* ip,const char* port,const char* password){
    if(std::strlen(password)<4)return -1001;
    status(c,0x408);
    auto fail=[&](std::int32_t result){if(result<0){status(c,0x508);close_socket(c);}return result;};
    auto result=open_datagram(c.runtime.transport,c.exchange,ip,port,c.datagram);if(result<0)return fail(result);
    const auto wire=sender(c);
    result=nbnet::initialize(c.protocol,password,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=nbnet::move(c.protocol,1,1,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=nbnet::left(c.protocol,0,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=nbnet::lock_left(c.protocol,0,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=nbnet::right(c.protocol,0,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=nbnet::wheel(c.protocol,0,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    c.runtime.driver={&c,check,move,left,lock_left,right,wheel,again};
    char description[64];std::uint64_t speed;
    if(c.adapter(ip,description,64,&speed,c.host)&&!std::strncmp(description,"UsbNcm Host Device",18)){
        if(*c.notification_pending)c.persistent_message(c.message_user,0,nbnet_labels::ncm_dialog[c.runtime.current_language()]);
        else{toast(c,nbnet_labels::ncm_a);toast(c,nbnet_labels::ncm_b);toast(c,nbnet_labels::ncm_c);}
    }
    toast(c,nbnet_labels::advice_a);toast(c,nbnet_labels::advice_b);toast(c,nbnet_labels::advice_c);
    status(c,8);
    return result;
}
}
