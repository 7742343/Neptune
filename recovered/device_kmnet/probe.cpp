#include "device_kmnet.hpp"
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstring>
namespace D=neptune::devices;namespace K=D::kmnet;
namespace {
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
struct Reader{const unsigned char* p;std::size_t n;void read(void* dst,std::size_t size){if(size>n)throw std::runtime_error("short input");std::memcpy(dst,p,size);p+=size;n-=size;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}};
struct Effects {
    D::Exchange* exchange;std::int64_t ticks;std::int32_t send_result;std::vector<std::string> events;static Effects* active;
    static BOOL WINAPI counter(LARGE_INTEGER* value){auto& e=*active;value->QuadPart=e.ticks;e.events.push_back("counter:"+std::to_string(e.ticks));return TRUE;}
    static int WSAAPI send(SOCKET socket,const char* bytes,int length,int flags,const sockaddr* to,int to_length){auto& e=*active;e.events.push_back("send:"+std::to_string(socket)+":"+std::to_string(length)+":"+std::to_string(flags)+":"+std::to_string(to_length)+":"+hex(bytes,length)+":"+hex(to,to_length)+":"+std::to_string(e.exchange->sent_at)+":"+std::to_string(e.exchange->awaiting_reply));return e.send_result;}
};
Effects* Effects::active=nullptr;
}
extern "C" __declspec(dllexport) int kmnet_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
    Reader in{static_cast<const unsigned char*>(input),size};if(in.get<std::uint32_t>()!=0x4b4d504e)return 1;
    const auto mode=in.get<std::uint32_t>();K::State state;D::Transport transport;D::Exchange exchange;D::Counter clock;Effects effects{};Effects::active=&effects;effects.exchange=&exchange;
    in.read(&state.packet,72);state.mask=in.get<std::uint32_t>();exchange.awaiting_reply=in.get<std::uint8_t>();exchange.sent_at=in.get<std::int64_t>();transport.socket=in.get<std::uint64_t>();in.read(&exchange.destination,16);
    clock.ticks_per_ms=in.get<std::int64_t>();effects.ticks=in.get<std::int64_t>();effects.send_result=in.get<std::int32_t>();const auto x=in.get<std::uint32_t>(),y=in.get<std::uint32_t>();const auto limit=in.get<std::uint64_t>();char uuid[64];in.read(uuid,64);if(uuid[63])return 2;std::uint8_t reply[64];in.read(reply,64);const auto length=in.get<std::int32_t>();if(in.n)return 2;
    clock.query=Effects::counter;K::Sender sender{transport,exchange,clock,Effects::send};std::int64_t result=0;
    switch(mode){case 0:result=K::initialize(state,uuid,sender);break;case 1:result=K::set_button0(state,static_cast<std::uint8_t>(x),sender);break;case 2:result=K::set_mask0(state,static_cast<std::uint8_t>(x),sender);break;case 3:result=K::move(state,static_cast<std::uint16_t>(x),static_cast<std::uint16_t>(y),sender);break;case 4:result=K::set_button1(state,static_cast<std::uint8_t>(x),sender);break;case 5:result=K::set_argument(state,x,y,sender);break;case 6:result=K::wheel(state,static_cast<std::uint16_t>(x),sender);break;case 7:result=K::query(state,sender);break;case 8:result=K::parse_hex(uuid,limit);break;case 9:result=K::parse_reply(state,reply,length);break;default:return 2;}
    std::ostringstream out;out<<"{\"return\":"<<result<<",\"packet\":\""<<hex(&state.packet,72)<<"\",\"mask\":"<<state.mask<<",\"awaiting\":"<<unsigned(exchange.awaiting_reply)<<",\"sent_at\":"<<exchange.sent_at<<",\"events\":[";
    for(std::size_t i=0;i<effects.events.size();++i){if(i)out<<',';out<<'"'<<effects.events[i]<<'"';}out<<"]}";const auto text=out.str();if(text.size()+1>capacity)return 3;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 4;}}
