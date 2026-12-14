#include "device_network_link.hpp"
#include "network_labels.hpp"
#include "../device_movement/device_labels.hpp"
#include <cstdlib>
#include <cstring>
namespace neptune::devices::network_link {
namespace {
kmnet::Sender sender(Context& c){return {c.runtime.transport,c.exchange,c.clock,c.send};}
std::int32_t check(void* p,std::uint8_t wait){auto& c=*static_cast<Context*>(p);return kmnet::check(c.protocol,c.runtime.transport,c.exchange,c.clock,wait,c.datagram);}
std::int32_t move(void* p,std::uint16_t x,std::uint16_t y){auto& c=*static_cast<Context*>(p);return kmnet::move(c.protocol,x,y,sender(c));}
std::int32_t left(void* p,std::uint8_t v){auto& c=*static_cast<Context*>(p);return kmnet::set_button0(c.protocol,v,sender(c));}
std::int32_t mask(void* p,std::uint8_t v){auto& c=*static_cast<Context*>(p);return kmnet::set_mask0(c.protocol,v,sender(c));}
std::int32_t right(void* p,std::uint8_t v){auto& c=*static_cast<Context*>(p);return kmnet::set_button1(c.protocol,v,sender(c));}
std::int32_t wheel(void* p,std::uint16_t v){auto& c=*static_cast<Context*>(p);return kmnet::wheel(c.protocol,v,sender(c));}
std::int32_t again(void* p){return reconnect(*static_cast<Context*>(p));}
void status(Context& c,std::uint16_t v){publish_status(c.runtime.status,v,0);}
void toast(Context& c,const char16_t* const* table){c.environment.toast(c.environment.user,table[c.runtime.current_language()],nullptr,0);}
void identified(Context& c){const std::uint64_t args[]{reinterpret_cast<std::uintptr_t>(labels::device_names[c.runtime.status.value&255])};c.environment.toast(c.environment.user,network_labels::identified[c.runtime.current_language()],args,1);}
void advice(Context& c){toast(c,network_labels::advice_a);toast(c,network_labels::advice_b);}
void close_socket(Context& c){if(c.runtime.transport.socket!=INVALID_SOCKET){c.environment.close_socket(c.runtime.transport.socket);c.runtime.transport.socket=INVALID_SOCKET;}}
bool default_address(const char* ip,const char* port,const char* uuid,bool insensitive){return !std::memcmp(ip,"192.168.2.188",13)&&!std::memcmp(port,"1000",4)&&!(insensitive?::_strnicmp(uuid,"25ABDBB2",8):std::memcmp(uuid,"25ABDBB2",8));}
}
bool uses_network_dispatch(const Context& c){const auto& d=c.runtime.driver;return d.user==&c&&d.check==check&&d.move==move&&d.operation_c8==left&&d.operation_d0==mask&&d.right_button==right&&d.operation_e0==wheel&&d.reconnect==again;}
std::int32_t reconnect(Context& c){close_socket(c);return connect(c,c.saved_ip.data(),c.saved_port.data(),c.saved_uuid.data());}
std::int32_t connect(Context& c,const char* ip,const char* port,const char* uuid){
    if(std::strlen(uuid)<4)return -1000;
    status(c,0x401);
    auto fail=[&](std::int32_t value){if(value<0){status(c,0x501);close_socket(c);}return value;};
    auto result=open_datagram(c.runtime.transport,c.exchange,ip,port,c.datagram);if(result<0)return fail(result);
    const auto wire=sender(c);
    result=kmnet::initialize(c.protocol,uuid,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=kmnet::move(c.protocol,1,1,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=kmnet::set_button0(c.protocol,0,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=kmnet::set_mask0(c.protocol,0,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=kmnet::set_button1(c.protocol,0,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=kmnet::wheel(c.protocol,0,wire);if(result<0)return fail(result);
    result=check(&c,1);if(result!=1)return fail(result);
    result=kmnet::set_argument(c.protocol,0,0,wire);
    if(result<0||(result=check(&c,1))!=1)c.exchange.awaiting_reply=0;
    auto query_result=kmnet::query(c.protocol,wire);
    if(query_result<0||(query_result=check(&c,1))!=1)c.exchange.awaiting_reply=0;
    close_socket(c);
    result=open_datagram(c.runtime.transport,c.exchange,ip,port,c.datagram);if(result<0)return fail(result);
    c.runtime.driver={&c,check,move,left,mask,right,wheel,again};
    char description[64];std::uint64_t speed;
    if(!c.topology.adapter(ip,description,64,&speed,c.host)){
        if(c.exchange.received==4||default_address(ip,port,uuid,false)){c.exchange.interval=10000;status(c,6);identified(c);advice(c);}
        else if(query_result==1){status(c,7);identified(c);advice(c);}
        else{status(c,1);identified(c);}
        return result;
    }
    const bool ndis=!std::strncmp(description,"Remote NDIS based Internet Sharing Device",41);
    const bool ncm=!ndis&&!std::strncmp(description,"UsbNcm Host Device",18);
    if(ndis||ncm){
        status(c,3);
        if(ncm){
            if(*c.notification_pending)c.persistent_message(c.message_user,0,network_labels::ncm_dialog[c.runtime.current_language()]);
            else{toast(c,network_labels::ncm_a);toast(c,network_labels::ncm_b);toast(c,network_labels::ncm_c);}
        }
        return result;
    }
    const bool usb=!std::strncmp(description,"USB2.0 Ethernet Adapter",23)||!std::strncmp(description,"USB 2.0 Ethernet Adapter",24);
    const auto owner=c.topology.owner(ip,static_cast<std::uint16_t>(std::atoi(port)),c.host);
    if(owner){
        if(c.topology.matches(owner,0x785d7c86,c.processes))status(c,4);
        else if(c.topology.matches(owner,0x35d2752d,c.processes)){c.exchange.interval=10000;status(c,5);}
        else status(c,c.topology.find(0x664560e8,c.processes)?4:1);
        return result;
    }
    if(c.exchange.received==4||default_address(ip,port,uuid,true)){c.exchange.interval=10000;status(c,6);identified(c);advice(c);return result;}
    if(usb&&speed==100000000){status(c,2);toast(c,network_labels::usb_warning);identified(c);return result;}
    if(query_result!=1){status(c,1);return result;}
    if(!std::memcmp(port,"6666",4)&&!std::memcmp(uuid,"66666666",8)){status(c,21);return result;}
    status(c,7);identified(c);advice(c);toast(c,network_labels::fast_a);toast(c,network_labels::fast_b);toast(c,network_labels::fast_c);return result;
}
}
