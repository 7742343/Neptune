#include "device_serial_commands.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace D=neptune::devices;namespace S=D::serial_command;
namespace {
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
struct Reader {const unsigned char* p;std::size_t n;void read(void* dest,std::size_t size){if(size>n)throw std::runtime_error("input");std::memcpy(dest,p,size);p+=size;n-=size;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}};
struct Effects {
 D::Transport* transport;D::Exchange* exchange;std::int64_t ticks;std::int32_t write_result,completion,adjust;DWORD error_code,count;std::vector<std::string> events;static Effects* active;
 std::string state()const{return std::to_string(exchange->awaiting_reply)+":"+std::to_string(exchange->received)+":"+std::to_string(transport->pending);}
 static BOOL WINAPI counter(LARGE_INTEGER* value){auto& e=*active;value->QuadPart=e.ticks;e.events.push_back("counter:"+std::to_string(e.ticks));return TRUE;}
 static BOOL WINAPI write(HANDLE,const void* bytes,DWORD size,DWORD* count,OVERLAPPED*){auto& e=*active;e.count=size+e.adjust;*count=e.count;e.events.push_back("write:"+hex(bytes,size)+":"+e.state());return e.write_result;}
 static BOOL WINAPI complete(HANDLE,OVERLAPPED*,DWORD* count,BOOL wait){auto& e=*active;*count=e.count;e.events.push_back("complete:"+std::to_string(wait)+":"+e.state());return e.completion;}
 static DWORD WINAPI error(){auto& e=*active;e.events.push_back("error:"+std::to_string(e.error_code));return e.error_code;}
};Effects* Effects::active=nullptr;
}
extern "C" __declspec(dllexport) int serial_commands_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
 Reader in{static_cast<const unsigned char*>(input),size};if(in.get<std::uint32_t>()!=0x5343504e)return 1;
 const auto mode=in.get<std::uint32_t>(),x=in.get<std::uint32_t>(),y=in.get<std::uint32_t>();S::BinaryState binary{in.get<std::uint8_t>()};D::Transport transport;D::Exchange exchange;D::Counter clock;Effects effects{};Effects::active=&effects;effects.transport=&transport;effects.exchange=&exchange;
 exchange.awaiting_reply=in.get<std::uint8_t>();transport.pending=in.get<std::uint8_t>();exchange.received=in.get<std::int32_t>();exchange.sent_at=in.get<std::int64_t>();exchange.interval=in.get<std::int64_t>();clock.ticks_per_ms=in.get<std::int64_t>();effects.ticks=in.get<std::int64_t>();effects.write_result=in.get<std::int32_t>();effects.error_code=in.get<DWORD>();effects.completion=in.get<std::int32_t>();effects.adjust=in.get<std::int32_t>();
 std::uint8_t bytes[64],expected[64];in.read(bytes,64);in.read(expected,64);const auto length=in.get<std::int32_t>(),expected_length=in.get<std::int32_t>();if(in.n||length<0||length>64||expected_length<0||expected_length>64)return 2;
 clock.query=Effects::counter;S::Sender sender{transport,exchange,clock};sender.api.write=Effects::write;sender.api.result=Effects::complete;sender.api.error=Effects::error;
 const auto policy=mode<5?S::ReplyMode::wait:S::ReplyMode::discard_after_send;std::int32_t result=0;
 switch(mode){case 0:case 5:result=S::left(static_cast<std::uint8_t>(x),policy,sender);break;case 1:case 6:result=S::lock_left(static_cast<std::uint8_t>(x),policy,sender);break;case 2:case 7:result=S::move(static_cast<std::int16_t>(x),static_cast<std::int16_t>(y),policy,sender);break;case 3:case 8:result=S::right(static_cast<std::uint8_t>(x),policy,sender);break;case 4:case 9:result=S::wheel(static_cast<std::int16_t>(x),policy,sender);break;
 case 10:result=S::binary_left(binary,static_cast<std::uint8_t>(x),sender);break;case 11:result=S::binary_right(binary,static_cast<std::uint8_t>(x),sender);break;case 12:result=S::binary_move(binary,static_cast<std::int16_t>(x),static_cast<std::int16_t>(y),sender);break;case 13:result=S::binary_wheel(binary,static_cast<std::int16_t>(x),sender);break;case 14:result=S::configure(x,sender);break;case 15:result=S::parse_exact(bytes,length,expected,expected_length);break;case 16:result=S::parse_status(bytes);break;case 17:result=S::parse_prompt(bytes,length);break;default:return 2;}
 std::ostringstream out;out<<"{\"return\":"<<result<<",\"buttons\":"<<unsigned(binary.buttons)<<",\"awaiting\":"<<unsigned(exchange.awaiting_reply)<<",\"pending\":"<<unsigned(transport.pending)<<",\"received\":"<<exchange.received<<",\"sent_at\":"<<exchange.sent_at<<",\"interval\":"<<exchange.interval<<",\"events\":[";
 for(std::size_t i=0;i<effects.events.size();++i){if(i)out<<',';out<<'"'<<effects.events[i]<<'"';}out<<"]}";const auto text=out.str();if(text.size()+1>capacity)return 3;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 4;}}
