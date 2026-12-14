#include "device_network_link.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace D=neptune::devices;namespace N=D::network_link;namespace H=D::host_info;namespace P=neptune::recovered;
namespace {
struct Reader{const unsigned char* p;std::size_t n;void read(void* d,std::size_t l){if(l>n)throw std::runtime_error("input");std::memcpy(d,p,l);p+=l;n-=l;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}};
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
std::string wide(const char16_t* p){return hex(p,std::char_traits<char16_t>::length(p)*2);}
struct Effects {
 D::Runtime* runtime;D::Exchange* exchange;std::int32_t open_fail,send_fail,receive_fail,receive_kind;std::uint32_t opens=0,sends=0;std::int64_t ticks=0;std::uint8_t adapter_found,match1,match2;std::uint32_t owner_pid,find_pid;std::uint64_t speed;char description[64];std::vector<std::uint8_t> request;std::vector<std::string> events;static Effects* active;
 std::string state()const{return std::to_string(runtime->status.value)+":"+std::to_string(exchange->awaiting_reply)+":"+std::to_string(exchange->received)+":"+std::to_string(exchange->interval);}
 static BOOL WINAPI counter(LARGE_INTEGER* value){auto& e=*active;value->QuadPart=(e.ticks+=100000);e.events.push_back("counter:"+std::to_string(e.ticks));return TRUE;}
 static int WSAAPI startup(WORD,WSADATA* w){auto& e=*active;++e.opens;w->wVersion=0x202;e.events.push_back("open:"+std::to_string(e.opens)+":"+e.state());return e.open_fail==static_cast<int>(e.opens)?1:0;}
 static SOCKET WSAAPI socket(int,int,int){auto& e=*active;e.events.push_back("socket:"+std::to_string(e.opens));return 0x2eb0+e.opens;}
 static int WSAAPI ioctl(SOCKET,long,u_long*){active->events.push_back("ioctl");return 0;}
 static int WSAAPI pton(int,const char* text,void* out){active->events.push_back(std::string("pton:")+text);return ::InetPtonA(AF_INET,text,out);}
 static int WSAAPI send(SOCKET,const char* data,int length,int,const sockaddr*,int){auto& e=*active;const auto i=e.sends++;e.request.assign(data,data+length);e.events.push_back("send:"+std::to_string(i)+":"+hex(data,length)+":"+e.state());return e.send_fail==static_cast<int>(i)?-1:length;}
 static int WSAAPI receive(SOCKET,char* data,int,int,sockaddr*,int*){auto& e=*active;const auto i=e.sends-1;e.events.push_back("receive:"+std::to_string(i)+":"+e.state());if(e.receive_fail==static_cast<int>(i)&&e.receive_kind==0)return -1;std::memcpy(data,e.request.data(),16);if(e.receive_fail==static_cast<int>(i)){if(e.receive_kind==1)data[8]^=1;else if(e.receive_kind==2){std::memset(data,0,4);return 4;}}return 16;}
 static int WSAAPI error(){active->events.push_back("error:10061");return 10061;}
 static int WSAAPI close(SOCKET s){active->events.push_back("close:"+std::to_string(s)+":"+active->state());return 0;}
 static bool adapter(const char* ip,char* out,std::uint32_t capacity,std::uint64_t* speed,const H::Api&){auto& e=*active;e.events.push_back(std::string("adapter:")+ip+":"+std::to_string(capacity));*speed=e.speed;std::memcpy(out,e.description,64);return e.adapter_found!=0;}
 static std::uint32_t owner(const char* ip,std::uint16_t port,const H::Api&){auto& e=*active;e.events.push_back(std::string("owner:")+ip+":"+std::to_string(port));return e.owner_pid;}
 static bool match(std::uint32_t pid,std::uint32_t hash,const P::ProcessLookupEnvironment&){auto& e=*active;e.events.push_back("match:"+std::to_string(pid)+":"+std::to_string(hash));return (hash==0x785d7c86?e.match1:e.match2)!=0;}
 static std::uint32_t find(std::uint32_t hash,const P::ProcessLookupEnvironment&){auto& e=*active;e.events.push_back("find:"+std::to_string(hash));return e.find_pid;}
 static void toast(void*,const char16_t* text,const std::uint64_t* args,std::uint32_t count){auto& e=*active;auto s="toast:"+wide(text);if(count){if(count!=1)throw std::runtime_error("toast args");s+=":"+std::string(reinterpret_cast<const char*>(args[0]));}e.events.push_back(s+":"+e.state());}
 static void message(void*,std::uint8_t kind,const char16_t* text){active->events.push_back("message:"+std::to_string(kind)+":"+wide(text)+":"+active->state());}
};Effects* Effects::active=nullptr;
}
extern "C" __declspec(dllexport) int network_link_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
 Reader in{static_cast<const unsigned char*>(input),size};if(in.get<std::uint32_t>()!=0x4e4c504e)return 1;D::Runtime r;D::Exchange exchange;D::Counter clock;D::kmnet::State protocol;Effects e{};Effects::active=&e;e.runtime=&r;e.exchange=&exchange;
 r.language=in.get<std::uint32_t>();e.open_fail=in.get<std::int32_t>();e.send_fail=in.get<std::int32_t>();e.receive_fail=in.get<std::int32_t>();e.receive_kind=in.get<std::int32_t>();e.adapter_found=in.get<std::uint8_t>();e.match1=in.get<std::uint8_t>();e.match2=in.get<std::uint8_t>();auto pending=in.get<std::uint8_t>();e.owner_pid=in.get<std::uint32_t>();e.find_pid=in.get<std::uint32_t>();e.speed=in.get<std::uint64_t>();
 char ip[16],port[8],uuid[32];in.read(ip,16);in.read(port,8);in.read(uuid,32);in.read(e.description,64);in.read(&protocol.packet,72);protocol.mask=in.get<std::uint32_t>();exchange.awaiting_reply=in.get<std::uint8_t>();exchange.received=in.get<std::int32_t>();exchange.interval=in.get<std::int64_t>();if(in.n||r.language>=13||ip[15]||port[7]||uuid[31]||e.description[63])return 2;
 std::memset(r.status.buffers,0xa5,sizeof(r.status.buffers));D::reset_dispatch(r.driver);clock.query=Effects::counter;D::Environment env{&e,Effects::toast,nullptr};env.close_socket=Effects::close;
 N::Context c{r,exchange,protocol,clock,env,{nullptr,nullptr,nullptr},{},&e,Effects::message,&pending};c.datagram.startup=Effects::startup;c.datagram.socket=Effects::socket;c.datagram.ioctl=Effects::ioctl;c.datagram.pton=Effects::pton;c.datagram.receive=Effects::receive;c.datagram.last_error=Effects::error;c.send=Effects::send;c.topology={Effects::adapter,Effects::owner,Effects::match,Effects::find};
 const auto result=N::connect(c,ip,port,uuid);
 std::ostringstream out;out<<"{\"return\":"<<result<<",\"status\":"<<r.status.value<<",\"connected\":"<<unsigned(r.status.connected)<<",\"buffer_index\":"<<r.status.buffer_index<<",\"buffers\":\""<<hex(r.status.buffers,sizeof(r.status.buffers))<<"\",\"bound\":"<<unsigned(N::uses_network_dispatch(c))<<",\"socket\":"<<r.transport.socket<<",\"awaiting\":"<<unsigned(exchange.awaiting_reply)<<",\"received\":"<<exchange.received<<",\"sent_at\":"<<exchange.sent_at<<",\"interval\":"<<exchange.interval<<",\"packet\":\""<<hex(&protocol.packet,72)<<"\",\"mask\":"<<protocol.mask<<",\"events\":[";
 for(std::size_t i=0;i<e.events.size();++i){if(i)out<<',';out<<'"'<<e.events[i]<<'"';}out<<"]}";const auto text=out.str();if(text.size()+1>capacity)return 3;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 4;}}
