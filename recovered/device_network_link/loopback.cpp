#include "device_network_link.hpp"
#include <array>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
namespace D=neptune::devices;namespace N=D::network_link;namespace P=neptune::recovered;
namespace {
void* allocate(void* heap,std::uint32_t size){return HeapAlloc(heap,0,size);}
void release(void* heap,void* p){HeapFree(heap,0,p);}
struct Notices{unsigned count=0;static void toast(void* p,const char16_t*,const std::uint64_t*,std::uint32_t){++static_cast<Notices*>(p)->count;}static void message(void* p,std::uint8_t,const char16_t*){++static_cast<Notices*>(p)->count;}};
}
int main(){
 char computer[256];DWORD length=sizeof(computer);if(!GetComputerNameA(computer,&length)||std::string(computer)!="PC-20260922EB2")return 90;
 WSADATA ws{};if(WSAStartup(0x202,&ws))return 1;SOCKET server=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(server==INVALID_SOCKET)return 2;
 DWORD timeout=3000;setsockopt(server,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));sockaddr_in endpoint{};endpoint.sin_family=AF_INET;endpoint.sin_addr.S_un.S_addr=htonl(INADDR_LOOPBACK);
 if(bind(server,reinterpret_cast<sockaddr*>(&endpoint),sizeof(endpoint)))return 3;int endpoint_size=sizeof(endpoint);if(getsockname(server,reinterpret_cast<sockaddr*>(&endpoint),&endpoint_size))return 4;
 unsigned replies=0,bytes=0;bool server_ok=true;
 const std::array<std::uint32_t,11> commands{0xaf3c2828,0xaede7345,0x9823ae8d,0x23234343,0x238d8212,0xffeead38,0xbbcdddac,0x21893668,0xaede7345,0x238d8212,0xffeead38};
 std::thread worker([&]{for(unsigned i=0;i<commands.size();++i){D::kmnet::Packet packet;sockaddr_in source{};int source_size=sizeof(source);const auto n=recvfrom(server,reinterpret_cast<char*>(&packet),sizeof(packet),0,reinterpret_cast<sockaddr*>(&source),&source_size);
   if(n<16||packet.sequence!=i||packet.command!=commands[i]||source.sin_addr.S_un.S_addr!=htonl(INADDR_LOOPBACK)){server_ok=false;break;}
   if(i==8&&(packet.x!=-19||packet.y!=31))server_ok=false;if(i==9&&packet.buttons!=2)server_ok=false;if(i==10&&packet.wheel!=-1)server_ok=false;
   bytes+=n;if(sendto(server,reinterpret_cast<const char*>(&packet),16,0,reinterpret_cast<const sockaddr*>(&source),source_size)!=16){server_ok=false;break;}++replies;
 }});
 D::Runtime runtime;D::Exchange exchange;D::kmnet::State protocol;D::Counter clock;LARGE_INTEGER frequency;QueryPerformanceFrequency(&frequency);clock.ticks_per_ms=frequency.QuadPart/1000;runtime.ticks_per_ms=clock.ticks_per_ms;
 D::reset_dispatch(runtime.driver);Notices notices;D::Environment environment{&notices,Notices::toast,nullptr};std::uint8_t pending=0;
 N::Context context{runtime,exchange,protocol,clock,environment,{GetProcessHeap(),allocate,release},P::make_win32_process_lookup_environment(),&notices,Notices::message,&pending};
 const auto port=std::to_string(ntohs(endpoint.sin_port));const auto result=N::connect(context,"127.0.0.1",port.c_str(),"AB12CD34");bool consumer_ok=result==0&&runtime.status.connected&&N::uses_network_dispatch(context);
 if(consumer_ok){auto& d=runtime.driver;consumer_ok=d.move(d.user,static_cast<std::uint16_t>(-19),31)==0&&d.check(d.user,1)==1;consumer_ok=consumer_ok&&d.right_button(d.user,1)==0&&d.check(d.user,1)==1;consumer_ok=consumer_ok&&d.operation_e0(d.user,static_cast<std::uint16_t>(-1))==0&&d.check(d.user,1)==1;}
 worker.join();const bool resets=protocol.packet.x==0&&protocol.packet.y==0&&protocol.packet.wheel==0;const bool pass=consumer_ok&&server_ok&&replies==11&&resets;
 if(runtime.transport.socket!=INVALID_SOCKET)closesocket(runtime.transport.socket);closesocket(server);WSACleanup();
 std::cout<<"{\"status\":\""<<(pass?"PASS":"FAIL")<<"\",\"connect_result\":"<<result<<",\"device_type\":"<<(runtime.status.value&255)<<",\"handshake_requests\":8,\"bound_consumer_requests\":3,\"roundtrips\":"<<replies<<",\"request_bytes\":"<<bytes<<",\"packet_resets\":"<<resets<<",\"only_loopback\":true,\"whole_application\":false,\"physical_device\":false}\n";return pass?0:5;
}
