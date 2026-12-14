#include "device_dhz.hpp"
#include "dhz_labels.hpp"
#include <charconv>
#include <cstring>
namespace neptune::devices::dhz {
void transform(const void* input,std::int32_t length,void* output,std::int32_t shift){
    const auto* in=static_cast<const std::uint8_t*>(input);auto* out=static_cast<std::uint8_t*>(output);
    for(std::int32_t i=0;i<length;++i){
        auto ch=in[i];const auto base=ch>='a'&&ch<='z'?'a':ch>='A'&&ch<='Z'?'A':0;
        if(base){const auto bits=static_cast<std::uint32_t>(shift)+ch-base;std::int32_t n;std::memcpy(&n,&bits,4);ch=static_cast<std::uint8_t>(n%26+base);}
        out[i]=ch;
    }
}
std::int32_t parse_reply(const State& s,const std::uint8_t* data,std::int32_t length){return length==s.length&&!std::memcmp(s.plain.data(),data,static_cast<std::uint32_t>(length))?1:-1;}
namespace {
std::int32_t parser(void* p,const std::uint8_t* d,std::int32_t n){return parse_reply(*static_cast<const State*>(p),d,n);}
std::int32_t transmit(Context& c){
    transform(c.protocol.plain.data(),c.protocol.length,c.exchange.bytes.data(),c.protocol.shift);
    return kmnet::Sender{c.runtime.transport,c.exchange,c.clock,c.send}.transmit(c.exchange.bytes.data(),c.protocol.length);
}
std::int32_t literal(Context& c,const char* text,std::int32_t n){std::memcpy(c.protocol.plain.data(),text,n);c.protocol.length=n;return transmit(c);}
char* decimal(char* out,std::int16_t value){return std::to_chars(out,out+7,static_cast<int>(value)).ptr;}
void close(Context& c){if(c.runtime.transport.socket!=INVALID_SOCKET){c.environment.close_socket(c.runtime.transport.socket);c.runtime.transport.socket=INVALID_SOCKET;}}
std::int32_t check_cb(void* p,std::uint8_t wait){return check(*static_cast<Context*>(p),wait);}
std::int32_t left_cb(void* p,std::uint8_t v){return left(*static_cast<Context*>(p),v);}
std::int32_t lock_cb(void* p,std::uint8_t v){return lock_left(*static_cast<Context*>(p),v);}
std::int32_t right_cb(void* p,std::uint8_t v){return right(*static_cast<Context*>(p),v);}
std::int32_t move_cb(void* p,std::uint16_t x,std::uint16_t y){return move(*static_cast<Context*>(p),static_cast<std::int16_t>(x),static_cast<std::int16_t>(y));}
std::int32_t wheel_cb(void* p,std::uint16_t v){return wheel(*static_cast<Context*>(p),static_cast<std::int16_t>(v));}
std::int32_t reconnect_cb(void* p){return reconnect(*static_cast<Context*>(p));}
}
std::int32_t check(Context& c,std::uint8_t wait){return poll_datagram(c.runtime.transport,c.exchange,c.clock,wait,parser,&c.protocol,c.datagram);}
std::int32_t left(Context& c,std::uint8_t v){return literal(c,v?"left(1)":"left(0)",7);}
std::int32_t lock_left(Context& c,std::uint8_t v){return literal(c,v?"mask_left(1)":"mask_left(0)",12);}
std::int32_t right(Context& c,std::uint8_t v){return literal(c,v?"right(1)":"right(0)",8);}
std::int32_t move(Context& c,std::int16_t x,std::int16_t y){
    auto* begin=reinterpret_cast<char*>(c.protocol.plain.data());std::memcpy(begin,"move(",5);auto* p=decimal(begin+5,x);*p++=',';p=decimal(p,y);*p++=')';*p=0;c.protocol.length=static_cast<std::int32_t>(p-begin);return transmit(c);
}
std::int32_t wheel(Context& c,std::int16_t value){
    auto* begin=reinterpret_cast<char*>(c.protocol.plain.data());std::memcpy(begin,"wheel(",6);auto* p=decimal(begin+6,value);*p++=')';*p=0;c.protocol.length=static_cast<std::int32_t>(p-begin);return transmit(c);
}
bool uses_dispatch(const Context& c){const auto& d=c.runtime.driver;return d.user==&c&&d.check==check_cb&&d.move==move_cb&&d.operation_c8==left_cb&&d.operation_d0==lock_cb&&d.right_button==right_cb&&d.operation_e0==wheel_cb&&d.reconnect==reconnect_cb;}
std::int32_t connect(Context& c,const char* ip,const char* port,const char* password){
    if(std::strlen(password)>3)return -1002;
    publish_status(c.runtime.status,0x409,0);c.protocol.shift=std::atoi(password);
    auto result=open_datagram(c.runtime.transport,c.exchange,ip,port,c.datagram);
    if(result>=0){
        result=move(c,1,1);if(result>=0)result=check(c,1);
        if(result==1){result=left(c,0);if(result>=0)result=check(c,1);}
        if(result==1){result=lock_left(c,0);if(result>=0)result=check(c,1);}
        if(result==1){result=right(c,0);if(result>=0)result=check(c,1);}
        if(result==1){result=wheel(c,0);if(result>=0)result=check(c,1);}
        if(result==1){
            c.runtime.driver={&c,check_cb,move_cb,left_cb,lock_cb,right_cb,wheel_cb,reconnect_cb};
            c.environment.toast(c.environment.user,dhz_labels::notice_a[c.runtime.current_language()],nullptr,0);
            c.environment.toast(c.environment.user,dhz_labels::notice_b[c.runtime.current_language()],nullptr,0);
            publish_status(c.runtime.status,9,0);return 1;
        }
    }
    if(result<0){publish_status(c.runtime.status,0x509,0);close(c);}return result;
}
std::int32_t reconnect(Context& c){close(c);return connect(c,c.saved_ip.data(),c.saved_port.data(),c.saved_password.data());}
}
