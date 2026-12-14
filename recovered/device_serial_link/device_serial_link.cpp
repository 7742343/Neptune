#include "device_serial_link.hpp"
#include "serial_labels.hpp"
#include "../device_network_link/network_labels.hpp"
#include "../device_movement/device_labels.hpp"
#include <cstring>

namespace neptune::devices::serial_link {
namespace {
using Mode=serial_command::ReplyMode;
serial_command::Sender wire(Context& c){return {c.runtime.transport,c.exchange,c.clock,c.api};}
std::int32_t prompt(void*,const std::uint8_t* p,std::int32_t n){return serial_command::parse_prompt(p,n);}
std::int32_t binary_reply(void*,const std::uint8_t* p,std::int32_t){return serial_command::parse_status(p);}
std::int32_t line(void*,const std::uint8_t* p,std::int32_t n){return n>=2&&p[n-2]=='\r'&&p[n-1]=='\n'?1:0;} // AB7C
std::int32_t poll(Context& c,ReplyParser parse=prompt){return poll_serial(c.runtime.transport,c.exchange,c.io,c.clock,1,parse,nullptr,c.api);}
std::int32_t command(Context& c,const char* value,ReplyParser parse=prompt){const auto result=wire(c).send(value,static_cast<std::uint32_t>(std::strlen(value)));return result<0?result:poll(c,parse);}
bool prefix(Context& c,const char* bytes,std::size_t n){return !std::memcmp(c.exchange.bytes.data(),bytes,n);}
void status(Context& c,std::uint16_t v){publish_status(c.runtime.status,v,0);}
void toast(Context& c,const char16_t* const* table){c.environment.toast(c.environment.user,table[c.runtime.current_language()],nullptr,0);}
void identified(Context& c,const char16_t* const* table=network_labels::identified){const std::uint64_t args[]{reinterpret_cast<std::uintptr_t>(labels::device_names[c.runtime.status.value&255])};c.environment.toast(c.environment.user,table[c.runtime.current_language()],args,1);}
void advice(Context& c){toast(c,network_labels::advice_a);toast(c,network_labels::advice_b);}
void close(Context& c){close_serial(c.runtime.transport,c.api);}
Mode mode(const Context& c){return c.dispatch==Dispatch::ascii_discard?Mode::discard_after_send:Mode::wait;}
std::int32_t check(void* p,std::uint8_t wait){auto& c=*static_cast<Context*>(p);return poll_serial(c.runtime.transport,c.exchange,c.io,c.clock,wait,c.dispatch==Dispatch::binary?binary_reply:prompt,nullptr,c.api);}
std::int32_t move(void* p,std::uint16_t x,std::uint16_t y){auto& c=*static_cast<Context*>(p);return c.dispatch==Dispatch::binary?serial_command::binary_move(c.binary,static_cast<std::int16_t>(x),static_cast<std::int16_t>(y),wire(c)):serial_command::move(static_cast<std::int16_t>(x),static_cast<std::int16_t>(y),mode(c),wire(c));}
std::int32_t left(void* p,std::uint8_t value){auto& c=*static_cast<Context*>(p);return c.dispatch==Dispatch::binary?serial_command::binary_left(c.binary,value,wire(c)):serial_command::left(value,mode(c),wire(c));}
std::int32_t lock(void* p,std::uint8_t value){auto& c=*static_cast<Context*>(p);return serial_command::lock_left(value,mode(c),wire(c));}
std::int32_t right(void* p,std::uint8_t value){auto& c=*static_cast<Context*>(p);return c.dispatch==Dispatch::binary?serial_command::binary_right(c.binary,value,wire(c)):serial_command::right(value,mode(c),wire(c));}
std::int32_t wheel(void* p,std::uint16_t value){auto& c=*static_cast<Context*>(p);return c.dispatch==Dispatch::binary?serial_command::binary_wheel(c.binary,static_cast<std::int16_t>(value),wire(c)):serial_command::wheel(static_cast<std::int16_t>(value),mode(c),wire(c));}
// Original C3C4 is installed only for unavailable device operations, not as a
// replacement for successful I/O or for an unrecovered business function.
std::int32_t absent_byte(void*,std::uint8_t){return 0;}
std::int32_t absent_word(void*,std::uint16_t){return 0;}
std::int32_t again(void* p){return reconnect(*static_cast<Context*>(p));}
void bind(Context& c,Dispatch dispatch,bool can_lock=true,bool can_wheel=true){
    c.dispatch=dispatch;c.lock_enabled=can_lock;c.wheel_enabled=can_wheel;
    c.runtime.driver={&c,check,move,left,can_lock?lock:absent_byte,right,can_wheel?wheel:absent_word,again};
}
void save(Context& c,const char* path,std::uint32_t baud){std::strcpy(c.saved_path.data(),path);c.saved_baud=baud;c.saved_overlapped=1;c.saved_interval=c.exchange.interval;}
void discarded(Context& c,const char* path,std::uint32_t baud,std::uint16_t type){
    bind(c,Dispatch::ascii_discard);c.exchange.awaiting_reply=0;c.exchange.interval=10000;status(c,type);identified(c);save(c,path,baud);
}
bool initialize(Context& c,bool lenient,bool moved,bool& can_lock,bool& can_wheel,std::int32_t& result){
    if(!moved){result=command(c,"km.move(1,1)\r\n");if(result!=1&&!lenient)return false;}
    result=command(c,"km.left(0)\r\n");if(result!=1&&!lenient)return false;
    result=command(c,"km.lock_ml(0)\r\n");can_lock=lenient||result==1;
    result=command(c,"km.right(0)\r\n");if(result!=1&&!lenient)return false;
    result=command(c,"km.wheel(0)\r\n");can_wheel=lenient||result==1;
    return true;
}
// Older no-ack firmware is recognized by the query/reply combination, then
// by three timeout replies. A CRLF reply to a reset is not an acceptance.
bool legacy_resets(Context& c,std::int32_t& result){
    result=command(c,"km.left(0)\r\n",line);if(result!=-5||c.exchange.received!=0)return false;
    result=command(c,"km.right(0)\r\n",line);if(result!=-5||c.exchange.received!=0)return false;
    result=command(c,"km.wheel(0)\r\n",line);return result==-5&&c.exchange.received==0;
}
}
std::int32_t reconnect(Context& c){close(c);const auto result=c.open(c.runtime.transport,c.exchange,c.saved_path.data(),c.saved_baud,c.saved_overlapped,c.api);c.exchange.interval=c.saved_interval;return result;}
std::array<std::uint32_t,7> dispatch_identity(const Context& c){
    if(c.dispatch==Dispatch::none)return {0xb370,0xc3c4,0xc3c4,0xc3c4,0xc3c4,0xc3c4,0xc3c4};
    if(c.dispatch==Dispatch::binary)return {0xb23c,0xc424,0xc36c,0xc3c4,0xc4d0,0xc54c,0xa8d4};
    if(c.dispatch==Dispatch::ascii_discard)return {0xba1c,0xc3fc,0xc338,0xc3c8,0xc49c,0xc528,0xa8d4};
    return {0xba1c,0xba90,0xba50,c.lock_enabled?0xba70u:0xc3c4u,0xbaa4,c.wheel_enabled?0xbac4u:0xc3c4u,0xa8d4};
}
std::int32_t connect(Context& c){
    enumeration::Ports ports;
    if(!enumeration::scan(ports,c.enumeration))return -110000;
    std::int32_t result=-110001;
    constexpr std::uint32_t bauds[]{4000000,115200,128000,256000,3000000};
    for(std::uint32_t index=0;index<ports.count;++index){
        const auto* path=ports.items[index].path;status(c,0x40b);unsigned changes=0;
        for(std::size_t b=0;b<5;++b){
            const auto baud=bauds[b];result=c.open(c.runtime.transport,c.exchange,path,baud,1,c.api);if(result<0)continue;
            bool version=false,moved=false,discard=false,ferrum=false,makcu=false,nb=false,mt1=false,mt8=false,vulcan=false;
            for(unsigned attempt=0;attempt<2;++attempt){result=command(c,"km.version()\r\n");if(result==1){version=true;break;}}
            if(!version){
                if(baud==3000000&&c.exchange.received==25&&prefix(c,"km.version(km.MAKCU)\r\n>>>",25)){discarded(c,path,baud,14);return 0;}
                if(baud==115200&&c.exchange.received>=10&&c.exchange.bytes[c.exchange.received-2]=='\r'&&c.exchange.bytes[c.exchange.received-1]=='\n'&&prefix(c,"neomouse",8)){discarded(c,path,baud,10);return 0;}
                if(baud==115200&&c.exchange.received>=9&&c.exchange.bytes[c.exchange.received-2]=='\r'&&c.exchange.bytes[c.exchange.received-1]=='\n'&&prefix(c,"kmbox: ",7)){discarded(c,path,baud,10);return 0;}
                if(baud==115200){
                    bool legacy=false;
                    for(unsigned attempt=0;attempt<2;++attempt){
                        result=command(c,"km.version()\r\n",line);
                        if(result==1&&prefix(c,"kmbox:",6)){
                            result=command(c,"km.move(0,0)\r\n",line);
                            if(result==-5&&c.exchange.received==0&&legacy_resets(c,result)){legacy=true;break;}
                        }
                    }
                    if(legacy){discarded(c,path,baud,25);return 0;}
                    for(unsigned attempt=0;attempt<2;++attempt){
                        result=command(c,"km.move(0,0)\r\n",line);
                        if(result==1&&c.exchange.received>=9&&prefix(c,"x:0,y:0",7)){
                            result=command(c,"km.version()\r\n",line);
                            if(result==-5&&c.exchange.received==0&&legacy_resets(c,result)){legacy=true;break;}
                        }
                    }
                    if(legacy){discarded(c,path,baud,25);return 0;}
                }
                result=command(c,"km.move(1,1)\r\n");if(result!=1){close(c);continue;}moved=true;
            }else{
                const auto* text=reinterpret_cast<const char*>(c.exchange.bytes.data());
                ferrum=std::strstr(text,"kmbox: Ferrum")!=nullptr;makcu=std::strstr(text,"km.MAKCU")!=nullptr;
                nb=std::strstr(text,".nb'")!=nullptr;
                if(std::strstr(text,"kmbox:   ")){discarded(c,path,baud,10);return 0;}
                if(makcu){
                    result=command(c,"km.device()\r\n");
                    if(result==1)discard=prefix(c,"km.device()\r\nR:M",16)||prefix(c,"R:M",3);
                    if(!discard){result=command(c,"km.mt1kc()\r\n");mt1=result==1&&prefix(c,"km.mt1kc()\r\n>>> ",16);}
                }
                if((makcu&&!discard&&!mt1)||(!makcu&&ferrum)){result=command(c,"net.mode()\r\n");const bool found=result==-5&&prefix(c,"MODE:",5);if(makcu)mt8=found;else vulcan=found;}
            }
            bool can_lock=false,can_wheel=false;
            if(!initialize(c,makcu,moved,can_lock,can_wheel,result)){close(c);continue;}
            if(makcu&&baud!=4000000&&changes<5){
                ++changes;serial_command::configure(4000000,wire(c));close(c);b=static_cast<std::size_t>(-1);continue;
            }
            if(discard){discarded(c,path,baud,static_cast<std::uint16_t>(15+(baud==4000000)));return 0;}
            bind(c,Dispatch::ascii_wait,can_lock,can_wheel);
            if(ferrum){status(c,vulcan?static_cast<std::uint16_t>(baud<3000000?22:23):13);if(vulcan){toast(c,serial_labels::fast_a);toast(c,serial_labels::fast_b);}}
            else if(nb){
                status(c,12);
                if(*c.notification_pending)c.persistent_message(c.message_user,0,serial_labels::nb_dialog[c.runtime.current_language()]);
                else{toast(c,serial_labels::nb_a);toast(c,serial_labels::nb_b);toast(c,serial_labels::nb_c);}
                toast(c,serial_labels::nb_d);identified(c);
            }else if(makcu){
                if(baud==4000000)c.exchange.interval=mt8||vulcan?0:10000;
                const auto type=static_cast<std::uint16_t>((vulcan?22:mt8?19:mt1?17:15)+(baud==4000000));status(c,type);
                if(mt8||mt1){identified(c);advice(c);}else identified(c,serial_labels::makcu_advice);
            }else{status(c,11);identified(c);}
            save(c,path,baud);return 0;
        }
        status(c,0x50b);status(c,0x41a);
        result=c.open(c.runtime.transport,c.exchange,path,57600,1,c.api);
        if(result>=0){
            const auto sender=wire(c);
            result=serial_command::binary_move(c.binary,1,1,sender);if(result>=0)result=poll(c,binary_reply);
            if(result==1){result=serial_command::binary_left(c.binary,0,sender);if(result>=0)result=poll(c,binary_reply);}
            if(result==1){result=serial_command::binary_right(c.binary,0,sender);if(result>=0)result=poll(c,binary_reply);}
            if(result==1){result=serial_command::binary_wheel(c.binary,0,sender);if(result>=0)result=poll(c,binary_reply);}
            if(result==1){bind(c,Dispatch::binary,false);status(c,26);save(c,path,57600);return result;}
        }
        status(c,0x51a);close(c);
    }
    return result;
}
}
