#include "device_nbnet.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace D=neptune::devices;namespace N=D::nbnet;
namespace {
std::string hex(const void* p,std::size_t n){std::ostringstream o;o<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)o<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return o.str();}
struct Reader {const unsigned char* p;std::size_t n;void read(void* out,std::size_t size){if(size>n)throw std::runtime_error("input");std::memcpy(out,p,size);p+=size;n-=size;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}};
struct Effects {
 D::Exchange* exchange;std::int64_t ticks;std::int32_t result;std::vector<std::string> events;static Effects* active;
 static BOOL WINAPI counter(LARGE_INTEGER* p){auto& e=*active;p->QuadPart=e.ticks;e.events.push_back("counter:"+std::to_string(e.ticks));return TRUE;}
 static int WSAAPI send(SOCKET socket,const char* bytes,int size,int flags,const sockaddr* destination,int dest_size){auto& e=*active;e.events.push_back("send:"+std::to_string(socket)+":"+std::to_string(size)+":"+std::to_string(flags)+":"+std::to_string(dest_size)+":"+hex(bytes,size)+":"+hex(destination,dest_size)+":"+std::to_string(e.exchange->sent_at)+":"+std::to_string(e.exchange->awaiting_reply));return e.result;}
};Effects* Effects::active=nullptr;
}
extern "C" __declspec(dllexport) int nbnet_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
 Reader in{static_cast<const unsigned char*>(input),size};const auto mode=in.get<std::uint32_t>(),x=in.get<std::uint32_t>(),y=in.get<std::uint32_t>();N::State state;in.read(state.key.data(),16);in.read(state.command.data(),7);std::array<std::uint8_t,16> iv;in.read(iv.data(),16);D::Transport transport;D::Exchange exchange;D::Counter clock;Effects e{};Effects::active=&e;e.exchange=&exchange;
 exchange.awaiting_reply=in.get<std::uint8_t>();exchange.sent_at=in.get<std::int64_t>();transport.socket=in.get<SOCKET>();in.read(&exchange.destination,16);clock.ticks_per_ms=in.get<std::int64_t>();e.ticks=in.get<std::int64_t>();e.result=in.get<std::int32_t>();clock.query=Effects::counter;
 char password[16];in.read(password,sizeof(password));std::array<std::uint8_t,160> reply;in.read(reply.data(),reply.size());const auto length=in.get<std::int32_t>();N::ParseScratch scratch;in.read(scratch.plaintext.data(),scratch.plaintext.size());if(in.n)return 1;
 const N::Sender sender{transport,exchange,clock,iv,Effects::send};std::int32_t result=0;
 switch(mode){case 0:result=N::initialize(state,password,sender);break;case 1:result=N::left(state,static_cast<std::uint8_t>(x),sender);break;case 2:result=N::lock_left(state,static_cast<std::uint8_t>(x),sender);break;case 3:result=N::move(state,static_cast<std::uint16_t>(x),static_cast<std::uint16_t>(y),sender);break;case 4:result=N::right(state,static_cast<std::uint8_t>(x),sender);break;case 5:result=N::wheel(state,static_cast<std::uint16_t>(x),sender);break;case 6:result=N::transmit(state,sender);break;case 7:result=N::parse_reply(state,reply.data(),length,scratch);break;default:return 1;}
 std::ostringstream o;o<<"{\"return\":"<<result<<",\"key\":\""<<hex(state.key.data(),16)<<"\",\"command\":\""<<hex(state.command.data(),7)<<"\",\"awaiting\":"<<unsigned(exchange.awaiting_reply)<<",\"sent_at\":"<<exchange.sent_at<<",\"events\":[";
 for(std::size_t i=0;i<e.events.size();++i){if(i)o<<',';o<<'"'<<e.events[i]<<'"';}o<<"]";if(mode==7)o<<",\"scratch\":\""<<hex(scratch.plaintext.data(),scratch.plaintext.size())<<"\"";o<<"}";const auto text=o.str();if(text.size()+1>capacity)return 2;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 3;}}
