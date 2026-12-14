#include "device_nbnet.hpp"
#include <cstring>
namespace neptune::devices::nbnet {
namespace {
void word(std::uint8_t* dest,std::uint16_t value){std::memcpy(dest,&value,2);}
std::int32_t parser(void* p,const std::uint8_t* bytes,std::int32_t length){ParseScratch scratch;return parse_reply(*static_cast<const State*>(p),bytes,length,scratch);}
}
std::int32_t parse_reply(const State& state,const std::uint8_t* bytes,std::int32_t length,ParseScratch& scratch){
    const auto result=neptune::recovered::crypto::aes128_cbc_decrypt_envelope(bytes,length,state.key.data(),scratch.plaintext.data());
    return static_cast<std::uint32_t>(result)<7u||scratch.plaintext[0]!=state.command[0]?-1:1;
}
std::int32_t check(State& state,Transport& transport,Exchange& exchange,const Counter& clock,std::uint8_t wait,const DatagramApi& api){return poll_datagram(transport,exchange,clock,wait,parser,&state,api);}
std::int32_t transmit(State& state,const Sender& sender){
    std::array<std::uint8_t,136> bytes;
    const auto length=neptune::recovered::crypto::aes128_cbc_encrypt_envelope(state.command.data(),7,state.key.data(),sender.iv.data(),bytes.data());
    if(length<1)return -1;
    const kmnet::Sender wire{sender.transport,sender.exchange,sender.clock,sender.send};return wire.transmit(bytes.data(),length);
}
std::int32_t initialize(State& state,const char* password,const Sender& sender){
    std::strcpy(reinterpret_cast<char*>(state.key.data()),password);std::memset(state.key.data()+8,'0',8);
    state.command={1,0,0,0,0,0,0};return transmit(state,sender);
}
std::int32_t left(State& state,std::uint8_t v,const Sender& sender){state.command[0]=3;word(state.command.data()+1,0x110);word(state.command.data()+3,v);word(state.command.data()+5,0);return transmit(state,sender);}
std::int32_t lock_left(State& state,std::uint8_t v,const Sender& sender){state.command={5,1,0,0x10,1,v,0};return transmit(state,sender);}
std::int32_t move(State& state,std::uint16_t x,std::uint16_t y,const Sender& sender){state.command[0]=8;word(state.command.data()+1,0);word(state.command.data()+3,x);word(state.command.data()+5,y);return transmit(state,sender);}
std::int32_t right(State& state,std::uint8_t v,const Sender& sender){state.command[0]=3;word(state.command.data()+1,0x111);word(state.command.data()+3,v);word(state.command.data()+5,0);return transmit(state,sender);}
std::int32_t wheel(State& state,std::uint16_t v,const Sender& sender){state.command[0]=3;word(state.command.data()+1,8);word(state.command.data()+3,v);word(state.command.data()+5,0);return transmit(state,sender);}
}
