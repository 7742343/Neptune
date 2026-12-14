#include "device_dhz.hpp"
#include <array>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
namespace D=neptune::devices;namespace N=D::dhz;
struct Notices {unsigned count=0;static void toast(void* p,const char16_t*,const std::uint64_t*,std::uint32_t){++static_cast<Notices*>(p)->count;}};
int main(){
 char computer[256];DWORD length=sizeof(computer);if(!GetComputerNameA(computer,&length)||std::string(computer)!="PC-20260922EB2")return 90;
 WSADATA ws{};if(WSAStartup(0x202,&ws))return 1;SOCKET server=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(server==INVALID_SOCKET)return 2;
 DWORD timeout=3000;setsockopt(server,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));sockaddr_in endpoint{};endpoint.sin_family=AF_INET;endpoint.sin_addr.S_un.S_addr=htonl(INADDR_LOOPBACK);
 if(bind(server,reinterpret_cast<sockaddr*>(&endpoint),sizeof(endpoint)))return 3;int endpoint_size=sizeof(endpoint);if(getsockname(server,reinterpret_cast<sockaddr*>(&endpoint),&endpoint_size))return 4;
 const std::vector<std::string> handshake{"move(1,1)","left(0)","mask_left(0)","right(0)","wheel(0)"};auto commands=handshake;
 commands.insert(commands.end(),{"left(1)","mask_left(1)","move(-19,31)","right(1)","wheel(-1)"});commands.insert(commands.end(),handshake.begin(),handshake.end());unsigned replies=0,request_bytes=0;bool server_ok=true;
 std::thread worker([&]{for(const auto& expected:commands){std::array<char,1024> packet{};sockaddr_in source{};int source_size=sizeof(source);const auto n=recvfrom(server,packet.data(),static_cast<int>(packet.size()),0,reinterpret_cast<sockaddr*>(&source),&source_size);
  auto encoded=expected;for(char& ch:encoded)if(ch>='a'&&ch<='z')ch=static_cast<char>('a'+(ch-'a'+17)%26);
  if(n!=static_cast<int>(encoded.size())||source.sin_addr.S_un.S_addr!=htonl(INADDR_LOOPBACK)||std::memcmp(packet.data(),encoded.data(),encoded.size())){server_ok=false;break;}request_bytes+=n;
  if(sendto(server,expected.data(),static_cast<int>(expected.size()),0,reinterpret_cast<const sockaddr*>(&source),source_size)!=static_cast<int>(expected.size())){server_ok=false;break;}++replies;
 }});
 D::Runtime runtime;D::Exchange exchange;N::State protocol;D::Counter clock;LARGE_INTEGER frequency;QueryPerformanceFrequency(&frequency);clock.ticks_per_ms=frequency.QuadPart/1000;runtime.ticks_per_ms=clock.ticks_per_ms;D::reset_dispatch(runtime.driver);
 Notices notices;D::Environment environment{&notices,Notices::toast,nullptr};N::Context context{runtime,exchange,protocol,clock,environment};const auto port=std::to_string(ntohs(endpoint.sin_port));std::strcpy(context.saved_ip.data(),"127.0.0.1");std::strcpy(context.saved_port.data(),port.c_str());std::strcpy(context.saved_password.data(),"17");
 const auto result=N::connect(context,context.saved_ip.data(),context.saved_port.data(),context.saved_password.data());bool consumer_ok=result==1&&runtime.status.connected&&runtime.status.value==9&&N::uses_dispatch(context);int reconnected=-999;
 if(consumer_ok){auto& d=runtime.driver;consumer_ok=d.operation_c8(d.user,1)==0&&d.check(d.user,1)==1;consumer_ok=consumer_ok&&d.operation_d0(d.user,1)==0&&d.check(d.user,1)==1;consumer_ok=consumer_ok&&d.move(d.user,static_cast<std::uint16_t>(-19),31)==0&&d.check(d.user,1)==1;consumer_ok=consumer_ok&&d.right_button(d.user,1)==0&&d.check(d.user,1)==1;consumer_ok=consumer_ok&&d.operation_e0(d.user,static_cast<std::uint16_t>(-1))==0&&d.check(d.user,1)==1;if(consumer_ok)reconnected=d.reconnect(d.user);consumer_ok=consumer_ok&&reconnected==1&&N::uses_dispatch(context)&&runtime.status.value==9;}
 worker.join();const bool pass=consumer_ok&&server_ok&&replies==15&&notices.count==4;if(runtime.transport.socket!=INVALID_SOCKET)closesocket(runtime.transport.socket);closesocket(server);WSACleanup();
 std::cout<<"{\"status\":\""<<(pass?"PASS":"FAIL")<<"\",\"connect_result\":"<<result<<",\"reconnect_result\":"<<reconnected<<",\"device_type\":"<<(runtime.status.value&255)<<",\"handshake_requests\":5,\"bound_consumer_requests\":5,\"reconnect_requests\":5,\"roundtrips\":"<<replies<<",\"request_bytes\":"<<request_bytes<<",\"notices\":"<<notices.count<<",\"only_loopback\":true,\"whole_application\":false,\"physical_device\":false}\n";return pass?0:5;
}
