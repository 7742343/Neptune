#include "device_kmnet.hpp"
#include <cstring>
namespace neptune::devices::kmnet {
namespace {
std::int32_t signed_word(std::uint16_t value){return value<0x8000?value:std::int32_t(value)-0x10000;}
std::uint32_t read32(const void* data){std::uint32_t value;std::memcpy(&value,data,4);return value;}
std::int32_t parser(void* state,const std::uint8_t* bytes,std::int32_t length){return parse_reply(*static_cast<const State*>(state),bytes,length);}
}
std::int32_t Sender::transmit(const void* bytes,std::int32_t length)const{
    exchange.sent_at=clock.now();
    const auto result=send(transport.socket,static_cast<const char*>(bytes),length,0,reinterpret_cast<const sockaddr*>(&exchange.destination),16);
    if(result==SOCKET_ERROR)return -2;
    exchange.awaiting_reply=1;return 0;
}
std::uint32_t parse_hex(const char* text,std::uint64_t limit){
    std::uint64_t index=text[0]=='0'&&(text[1]=='x'||text[1]=='X')?2:0;
    if(!limit)limit=UINT64_MAX;
    std::uint32_t value=0;
    while(index<limit){const auto c=static_cast<unsigned char>(text[index]);std::uint32_t digit;
        if(c>='0'&&c<='9')digit=c-'0';else if(c>='a'&&c<='f')digit=c-'a'+10;else if(c>='A'&&c<='F')digit=c-'A'+10;else break;
        value=(value<<4)+digit;++index;
    }
    return value;
}
std::int32_t parse_reply(const State& state,const void* data,std::int32_t length){
    const auto* bytes=static_cast<const std::uint8_t*>(data);
    if(length==4&&read32(bytes)==0)return 1;
    if(static_cast<std::uint32_t>(length)<16)return -1;
    return read32(bytes+8)==state.packet.sequence&&read32(bytes+12)==state.packet.command?1:-1;
}
std::int32_t check(State& state,Transport& transport,Exchange& exchange,const Counter& clock,std::uint8_t wait,const DatagramApi& api){return poll_datagram(transport,exchange,clock,wait,parser,&state,api);}
std::int32_t initialize(State& state,const char* uuid,const Sender& sender){
    auto& p=state.packet;p.uuid=parse_hex(uuid);p.sequence=0;p.command=0xaf3c2828;
    std::memset(reinterpret_cast<std::uint8_t*>(&p)+16,0,56);
    return sender.transmit(&p,16);
}
std::int32_t set_button0(State& state,std::uint8_t down,const Sender& sender){auto& p=state.packet;++p.sequence;p.command=0x9823ae8d;p.buttons=(p.buttons&~1u)|(down?1u:0u);return sender.transmit(&p,72);}
std::int32_t set_mask0(State& state,std::uint8_t enabled,const Sender& sender){auto& p=state.packet;++p.sequence;p.command=0x23234343;state.mask=(state.mask&~1u)|(enabled?1u:0u);p.argument=state.mask;return sender.transmit(&p,16);}
std::int32_t move(State& state,std::uint16_t x,std::uint16_t y,const Sender& sender){auto& p=state.packet;++p.sequence;p.x=signed_word(x);p.y=signed_word(y);p.command=0xaede7345;const auto result=sender.transmit(&p,72);p.x=p.y=0;return result;}
std::int32_t set_button1(State& state,std::uint8_t down,const Sender& sender){auto& p=state.packet;++p.sequence;p.command=0x238d8212;p.buttons=(p.buttons&~2u)|(down?2u:0u);return sender.transmit(&p,72);}
std::int32_t set_argument(State& state,std::uint32_t high,std::uint32_t low,const Sender& sender){auto& p=state.packet;++p.sequence;p.argument=(high<<24)|low;p.command=0xbbcdddac;return sender.transmit(&p,16);}
std::int32_t wheel(State& state,std::uint16_t delta,const Sender& sender){auto& p=state.packet;++p.sequence;p.wheel=signed_word(delta);p.command=0xffeead38;const auto result=sender.transmit(&p,72);p.wheel=0;return result;}
std::int32_t query(State& state,const Sender& sender){auto& p=state.packet;++p.sequence;p.command=0x21893668;return sender.transmit(&p,16);}
}
