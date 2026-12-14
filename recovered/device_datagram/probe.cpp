#include "device_datagram.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace D=neptune::devices;
namespace {
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
struct Reader {const unsigned char* p;std::size_t n;void read(void* dst,std::size_t size){if(size>n)throw std::runtime_error("short input");std::memcpy(dst,p,size);p+=size;n-=size;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}};
struct Effects {
    D::Exchange* state=nullptr;
    std::int32_t startup_result=0,ioctl_result=0,pton_result=1,port_result=0,parser_result=0;
    std::uint16_t version=0x202;std::uint64_t socket_result=0;
    std::array<unsigned char,4> ip{};std::vector<std::int64_t> times;
    std::vector<std::int32_t> receives,errors;std::size_t ti=0,ri=0;
    std::vector<std::string> events;static Effects* active;
    static int WSAAPI startup(WORD request,WSADATA* data){auto& e=*active;e.events.push_back("startup:"+std::to_string(request));data->wVersion=e.version;return e.startup_result;}
    static SOCKET WSAAPI socket(int af,int type,int protocol){auto& e=*active;e.events.push_back("socket:"+std::to_string(af)+":"+std::to_string(type)+":"+std::to_string(protocol));return e.socket_result;}
    static int WSAAPI ioctl(SOCKET socket,long command,u_long* arg){auto& e=*active;e.events.push_back("ioctl:"+std::to_string(socket)+":"+std::to_string(static_cast<std::uint32_t>(command))+":"+std::to_string(*arg));return e.ioctl_result;}
    static int WSAAPI pton(int af,PCSTR text,PVOID output){auto& e=*active;e.events.push_back("pton:"+std::to_string(af)+":"+hex(text,std::strlen(text)));std::memcpy(output,e.ip.data(),4);return e.pton_result;}
    static int parse_port(const char* text){auto& e=*active;e.events.push_back("port:"+hex(text,std::strlen(text)));return e.port_result;}
    static u_short WSAAPI network(u_short n){auto& e=*active;e.events.push_back("htons:"+std::to_string(n));return static_cast<u_short>((n>>8)|(n<<8));}
    static BOOL WINAPI counter(LARGE_INTEGER* value){auto& e=*active;if(e.ti==e.times.size())throw std::runtime_error("clock inputs exhausted");value->QuadPart=e.times[e.ti++];e.events.push_back("counter:"+std::to_string(value->QuadPart));return TRUE;}
    static int WSAAPI receive(SOCKET socket,char* buffer,int length,int flags,sockaddr* from,int* from_length){auto& e=*active;if(e.ri==e.receives.size())throw std::runtime_error("receive inputs exhausted");const auto i=e.ri++;e.events.push_back("receive:"+std::to_string(socket)+":"+std::to_string(length)+":"+std::to_string(flags)+":"+std::to_string(*from_length));if(length!=1024||*from_length!=16)throw std::runtime_error("wrong receive contract");for(unsigned j=0;j<16;++j)reinterpret_cast<unsigned char*>(from)[j]=static_cast<unsigned char>(0x70+i*19+j);*from_length=8;const int n=e.receives[i];if(n>1024)throw std::runtime_error("oversized receive input");for(int j=0;j<n;++j)buffer[j]=static_cast<char>(0x21+i*29+j*17);return n;}
    static int WSAAPI error(){auto& e=*active;if(!e.ri)throw std::runtime_error("no receive");const auto result=e.errors[e.ri-1];e.events.push_back("error:"+std::to_string(result));return result;}
    static std::int32_t parse(void* user,const std::uint8_t* data,std::int32_t n){auto& e=*static_cast<Effects*>(user);e.events.push_back("parse:"+std::to_string(n)+":"+std::to_string(e.state->awaiting_reply)+":"+hex(data,n));return e.parser_result;}
};
Effects* Effects::active=nullptr;
}
extern "C" __declspec(dllexport) int datagram_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
    Reader in{static_cast<const unsigned char*>(input),size};if(in.get<std::uint32_t>()!=0x4447504e)return 1;
    const auto mode=in.get<std::uint8_t>(),wait=in.get<std::uint8_t>();D::Transport t;D::Exchange s;D::Counter clock;Effects e;e.state=&s;Effects::active=&e;
    s.awaiting_reply=in.get<std::uint8_t>();t.socket=in.get<std::uint64_t>();s.sent_at=in.get<std::int64_t>();s.interval=in.get<std::int64_t>();s.received=in.get<std::int32_t>();
    in.read(s.bytes.data(),1024);in.read(&s.destination,16);in.read(&s.source,16);clock.ticks_per_ms=in.get<std::int64_t>();clock.query=Effects::counter;
    e.startup_result=in.get<std::int32_t>();e.version=in.get<std::uint16_t>();e.socket_result=in.get<std::uint64_t>();e.ioctl_result=in.get<std::int32_t>();e.pton_result=in.get<std::int32_t>();e.port_result=in.get<std::int32_t>();e.parser_result=in.get<std::int32_t>();in.read(e.ip.data(),4);
    char address[64],port[32];in.read(address,64);in.read(port,32);if(address[63]||port[31])return 2;
    auto n=in.get<std::uint32_t>();if(n>32)return 2;while(n--)e.times.push_back(in.get<std::int64_t>());
    n=in.get<std::uint32_t>();if(n>32)return 2;while(n--){e.receives.push_back(in.get<std::int32_t>());e.errors.push_back(in.get<std::int32_t>());}if(in.n)return 2;
    D::DatagramApi api{Effects::startup,Effects::socket,Effects::ioctl,Effects::pton,Effects::parse_port,Effects::network,Effects::receive,Effects::error};
    std::int64_t result=0;
    if(mode==0)result=D::open_datagram(t,s,address,port,api);
    else if(mode==1)result=D::poll_datagram(t,s,clock,wait,Effects::parse,&e,api);
    else if(mode==2)result=clock.now();else return 2;
    std::ostringstream out;out<<"{\"return\":"<<result<<",\"socket\":"<<t.socket<<",\"awaiting\":"<<unsigned(s.awaiting_reply)<<",\"sent_at\":"<<s.sent_at<<",\"interval\":"<<s.interval<<",\"received\":"<<s.received<<",\"bytes\":\""<<hex(s.bytes.data(),s.bytes.size())<<"\",\"destination\":\""<<hex(&s.destination,16)<<"\",\"source\":\""<<hex(&s.source,16)<<"\",\"events\":[";
    for(std::size_t i=0;i<e.events.size();++i){if(i)out<<',';out<<'"'<<e.events[i]<<'"';}out<<"]}";const auto text=out.str();if(text.size()+1>capacity)return 3;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(const std::exception& ex){if(capacity)strncpy(output,ex.what(),capacity-1);return 4;}}
