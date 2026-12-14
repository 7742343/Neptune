#include "device_serial_commands.hpp"
#include <algorithm>
#include <charconv>
#include <cstring>
namespace neptune::devices::serial_command {
std::int32_t Sender::send(const void* bytes,std::uint32_t size) const {return send_serial(transport,exchange,clock,bytes,size,api);}
namespace {
std::int32_t ascii(const char* bytes,std::uint32_t size,ReplyMode mode,const Sender& sender){
    const auto result=sender.send(bytes,size);
    if(result>=0&&mode==ReplyMode::discard_after_send)sender.exchange.awaiting_reply=0;
    return result;
}
// The original 94FC/B045C calls at these sites use only signed 16-bit values
// with decimal %d and fixed ASCII literals. No locale or arbitrary printf
// behavior is substituted for the rest of the original formatter.
char* decimal(char* out,std::int16_t value){return std::to_chars(out,out+7,static_cast<int>(value)).ptr;}
std::uint8_t clamp(std::int16_t value){return static_cast<std::uint8_t>(std::clamp<int>(value,-127,127));}
std::int32_t packet(std::uint8_t buttons,std::uint8_t x,std::uint8_t y,std::uint8_t wheel,const Sender& sender){
    const std::uint8_t bytes[]{0x57,0xab,0x02,buttons,x,y,wheel};return sender.send(bytes,sizeof(bytes));
}
}
std::int32_t left(std::uint8_t down,ReplyMode mode,const Sender& sender){return ascii(down?"km.left(1)\r\n":"km.left(0)\r\n",12,mode,sender);}
std::int32_t lock_left(std::uint8_t down,ReplyMode mode,const Sender& sender){return ascii(down?"km.lock_ml(1)\r\n":"km.lock_ml(0)\r\n",15,mode,sender);}
std::int32_t right(std::uint8_t down,ReplyMode mode,const Sender& sender){return ascii(down?"km.right(1)\r\n":"km.right(0)\r\n",13,mode,sender);}
std::int32_t move(std::int16_t x,std::int16_t y,ReplyMode mode,const Sender& sender){
    char bytes[64]="km.move(";char* p=decimal(bytes+8,x);*p++=',';p=decimal(p,y);std::memcpy(p,")\r\n",3);p+=3;
    return ascii(bytes,static_cast<std::uint32_t>(p-bytes),mode,sender);
}
std::int32_t wheel(std::int16_t value,ReplyMode mode,const Sender& sender){
    char bytes[64]="km.wheel(";char* p=decimal(bytes+9,value);std::memcpy(p,")\r\n",3);p+=3;
    return ascii(bytes,static_cast<std::uint32_t>(p-bytes),mode,sender);
}
std::int32_t binary_left(BinaryState& state,std::uint8_t down,const Sender& sender){
    state.buttons=static_cast<std::uint8_t>((state.buttons&0xfeu)|(down?1u:0u));return packet(state.buttons,0,0,0,sender);
}
std::int32_t binary_right(BinaryState& state,std::uint8_t down,const Sender& sender){
    state.buttons=static_cast<std::uint8_t>((state.buttons&0xfdu)|(down?2u:0u));return packet(state.buttons,0,0,0,sender);
}
std::int32_t binary_move(const BinaryState& state,std::int16_t x,std::int16_t y,const Sender& sender){return packet(state.buttons,clamp(x),clamp(y),0,sender);}
std::int32_t binary_wheel(const BinaryState& state,std::int16_t value,const Sender& sender){return packet(state.buttons,0,0,clamp(value),sender);}
std::int32_t configure(std::uint32_t value,const Sender& sender){
    const std::uint8_t bytes[]{0xde,0xad,0x05,0x00,0xa5,static_cast<std::uint8_t>(value),static_cast<std::uint8_t>(value>>8),static_cast<std::uint8_t>(value>>16),static_cast<std::uint8_t>(value>>24)};
    return sender.send(bytes,sizeof(bytes));
}
std::int32_t parse_exact(const std::uint8_t* bytes,std::int32_t length,const std::uint8_t* expected,std::int32_t expected_length){return length==expected_length&&!std::memcmp(bytes,expected,static_cast<std::uint32_t>(length))?1:-1;}
std::int32_t parse_status(const std::uint8_t* bytes){return bytes[0]==2||bytes[0]=='0'||bytes[0]=='2'?1:-1;}
std::int32_t parse_prompt(const std::uint8_t* bytes,std::int32_t length){return static_cast<std::uint32_t>(length)>=4&&bytes[length-4]=='>'&&bytes[length-3]=='>'&&bytes[length-2]=='>'&&bytes[length-1]==' '?1:0;}
}
