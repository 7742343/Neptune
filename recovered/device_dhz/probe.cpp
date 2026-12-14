#include "device_dhz.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace D=neptune::devices; namespace N=D::dhz;
namespace {
struct Reader {const unsigned char* p;std::size_t n;void read(void* d,std::size_t s){if(s>n)throw std::runtime_error("input");std::memcpy(d,p,s);p+=s;n-=s;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}};
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
struct Effects {
 D::Runtime* runtime;D::Exchange* exchange;N::State* protocol;
 std::int32_t open_failure,send_failure,receive_failure,receive_kind;unsigned opens=0,sends=0;std::int64_t ticks=0;std::vector<std::string> events;static Effects* active;
 std::string state()const{return std::to_string(runtime->status.value)+":"+std::to_string(exchange->awaiting_reply)+":"+std::to_string(exchange->received)+":"+std::to_string(exchange->interval);}
 static BOOL WINAPI counter(LARGE_INTEGER* value){auto& e=*active;value->QuadPart=(e.ticks+=100000);e.events.push_back("counter:"+std::to_string(e.ticks));return TRUE;}
 static int WSAAPI startup(WORD,WSADATA* w){auto& e=*active;++e.opens;w->wVersion=e.open_failure==2?0x201:0x202;e.events.push_back("open:"+std::to_string(e.opens)+":"+e.state());return e.open_failure==1?1:0;}
 static SOCKET WSAAPI socket(int,int,int){auto& e=*active;e.events.push_back("socket:"+std::to_string(e.opens));return e.open_failure==3?INVALID_SOCKET:0x2eb0+e.opens;}
 static int WSAAPI ioctl(SOCKET,long,u_long*){active->events.push_back("ioctl");return active->open_failure==4?-1:0;}
 static int WSAAPI pton(int,const char* text,void* out){auto& e=*active;e.events.push_back(std::string("pton:")+text);return e.open_failure==5 ? 0 : ::InetPtonA(AF_INET,text,out);}
 static int WSAAPI send(SOCKET,const char* data,int length,int,const sockaddr*,int){auto& e=*active;const auto i=e.sends++;e.events.push_back("send:"+std::to_string(i)+":"+hex(data,length)+":"+e.state());return e.send_failure==static_cast<int>(i)?-1:length;}
 static int WSAAPI receive(SOCKET,char* data,int,int,sockaddr*,int*){auto& e=*active;const auto i=e.sends-1;e.events.push_back("receive:"+std::to_string(i)+":"+e.state());const bool fail=e.receive_failure==static_cast<int>(i);if(fail&&(e.receive_kind==0||e.receive_kind==4))return -1;
  auto n=e.protocol->length;if(fail&&e.receive_kind==2)--n;std::memcpy(data,e.protocol->plain.data(),n);if(fail){if(e.receive_kind==1)data[0]^=1;else if(e.receive_kind==3)data[n++]='!';}return n;}
 static int WSAAPI error(){auto& e=*active;const int value=e.receive_kind==4?10035:10061;e.events.push_back("error:"+std::to_string(value));return value;}
 static int WSAAPI close(SOCKET s){auto& e=*active;e.events.push_back("close:"+std::to_string(s)+":"+e.state());return 0;}
 static void toast(void*,const char16_t* text,const std::uint64_t*,std::uint32_t n){if(n)throw std::runtime_error("toast args");auto& e=*active;e.events.push_back("toast:"+hex(text,std::char_traits<char16_t>::length(text)*2)+":"+e.state());}
};Effects* Effects::active=nullptr;
}
extern "C" __declspec(dllexport) int dhz_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
 Reader in{static_cast<const unsigned char*>(input),size};if(in.get<std::uint32_t>()!=0x44485a50)return 1;auto mode=in.get<std::uint32_t>();D::Runtime runtime;D::Exchange exchange;N::State protocol;D::Counter clock;Effects e{};Effects::active=&e;e.runtime=&runtime;e.exchange=&exchange;e.protocol=&protocol;
 runtime.language=in.get<std::uint32_t>();e.open_failure=in.get<std::int32_t>();e.send_failure=in.get<std::int32_t>();e.receive_failure=in.get<std::int32_t>();e.receive_kind=in.get<std::int32_t>();auto x=in.get<std::int32_t>(),y=in.get<std::int32_t>();protocol.shift=in.get<std::int32_t>();protocol.length=in.get<std::int32_t>();auto reply_length=in.get<std::int32_t>();
 char ip[16],port[8],password[16];in.read(ip,16);in.read(port,8);in.read(password,16);in.read(protocol.plain.data(),64);in.read(exchange.bytes.data(),1024);exchange.awaiting_reply=in.get<std::uint8_t>();exchange.received=in.get<std::int32_t>();exchange.interval=in.get<std::int64_t>();runtime.transport.socket=in.get<SOCKET>();
 if(in.n||mode>8||runtime.language>=13||ip[15]||port[5]||password[15]||protocol.length>64||reply_length>1024)return 2;
 std::memset(runtime.status.buffers,0xa5,sizeof(runtime.status.buffers));D::reset_dispatch(runtime.driver);clock.query=Effects::counter;D::Environment environment{&e,Effects::toast,nullptr};environment.close_socket=Effects::close;N::Context c{runtime,exchange,protocol,clock,environment};
 c.datagram.startup=Effects::startup;c.datagram.socket=Effects::socket;c.datagram.ioctl=Effects::ioctl;c.datagram.pton=Effects::pton;c.datagram.receive=Effects::receive;c.datagram.last_error=Effects::error;c.send=Effects::send;
 std::memcpy(c.saved_ip.data(),ip,16);std::memcpy(c.saved_port.data(),port,6);std::memcpy(c.saved_password.data(),password,9);
 int result=0;switch(mode){case 0:result=N::connect(c,ip,port,password);break;case 1:result=N::reconnect(c);break;case 2:result=N::left(c,static_cast<std::uint8_t>(x));break;case 3:result=N::lock_left(c,static_cast<std::uint8_t>(x));break;case 4:result=N::move(c,static_cast<std::int16_t>(x),static_cast<std::int16_t>(y));break;case 5:result=N::right(c,static_cast<std::uint8_t>(x));break;case 6:result=N::wheel(c,static_cast<std::int16_t>(x));break;case 7:N::transform(protocol.plain.data(),protocol.length,exchange.bytes.data(),protocol.shift);break;case 8:result=N::parse_reply(protocol,exchange.bytes.data(),reply_length);break;}
 std::ostringstream out;out<<"{\"return\":"<<result<<",\"status\":"<<runtime.status.value<<",\"connected\":"<<unsigned(runtime.status.connected)<<",\"buffer_index\":"<<runtime.status.buffer_index<<",\"buffers\":\""<<hex(runtime.status.buffers,sizeof(runtime.status.buffers))<<"\",\"bound\":"<<unsigned(N::uses_dispatch(c))<<",\"socket\":"<<runtime.transport.socket<<",\"awaiting\":"<<unsigned(exchange.awaiting_reply)<<",\"received\":"<<exchange.received<<",\"sent_at\":"<<exchange.sent_at<<",\"interval\":"<<exchange.interval<<",\"shift\":"<<protocol.shift<<",\"length\":"<<protocol.length<<",\"plain\":\""<<hex(protocol.plain.data(),64)<<"\",\"bytes\":\""<<hex(exchange.bytes.data(),1024)<<"\",\"caches\":\""<<hex(c.saved_ip.data(),16)<<hex(c.saved_port.data(),6)<<hex(c.saved_password.data(),9)<<"\",\"events\":[";
 for(std::size_t i=0;i<e.events.size();++i){if(i)out<<',';out<<'"'<<e.events[i]<<'"';}out<<"]}";auto text=out.str();if(text.size()+1>capacity)return 3;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 4;}}
