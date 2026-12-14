#include "device_nbnet_link.hpp"
#include <array>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
namespace D=neptune::devices;namespace N=D::nbnet_link;namespace C=neptune::recovered::crypto;
namespace {
void* allocate(void* heap,std::uint32_t size){return HeapAlloc(heap,0,size);}
void release(void* heap,void* p){HeapFree(heap,0,p);}
struct Notices {unsigned count=0;static void toast(void* p,const char16_t*,const std::uint64_t*,std::uint32_t){++static_cast<Notices*>(p)->count;}static void message(void* p,std::uint8_t,const char16_t*){++static_cast<Notices*>(p)->count;}};
}
int main(){
 char computer[256];DWORD length=sizeof(computer);if(!GetComputerNameA(computer,&length)||std::string(computer)!="PC-20260922EB2")return 90;
 WSADATA ws{};if(WSAStartup(0x202,&ws))return 1;SOCKET server=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(server==INVALID_SOCKET)return 2;
 DWORD timeout=3000;setsockopt(server,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));sockaddr_in endpoint{};endpoint.sin_family=AF_INET;endpoint.sin_addr.S_un.S_addr=htonl(INADDR_LOOPBACK);
 if(bind(server,reinterpret_cast<sockaddr*>(&endpoint),sizeof(endpoint)))return 3;int endpoint_size=sizeof(endpoint);if(getsockname(server,reinterpret_cast<sockaddr*>(&endpoint),&endpoint_size))return 4;
 const std::array<std::uint8_t,16> key{'A','B','1','2','C','D','3','4','0','0','0','0','0','0','0','0'},iv{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
 const std::array<std::array<std::uint8_t,7>,6> handshake{{{1,0,0,0,0,0,0},{8,0,0,1,0,1,0},{3,16,1,0,0,0,0},{5,1,0,16,1,0,0},{3,17,1,0,0,0,0},{3,8,0,0,0,0,0}}};
 std::vector<std::array<std::uint8_t,7>> commands(handshake.begin(),handshake.end());commands.push_back({8,0,0,237,255,31,0});commands.push_back({3,17,1,1,0,0,0});commands.push_back({3,8,0,255,255,0,0});commands.insert(commands.end(),handshake.begin(),handshake.end());
 unsigned replies=0,request_bytes=0;bool server_ok=true;
 std::thread worker([&]{for(const auto& expected:commands){std::array<std::uint8_t,160> packet{},plain{},reply{};sockaddr_in source{};int source_size=sizeof(source);const auto n=recvfrom(server,reinterpret_cast<char*>(packet.data()),packet.size(),0,reinterpret_cast<sockaddr*>(&source),&source_size);
  if(n!=32||source.sin_addr.S_un.S_addr!=htonl(INADDR_LOOPBACK)||std::memcmp(packet.data(),iv.data(),16)){server_ok=false;break;}
  const auto count=C::aes128_cbc_decrypt_envelope(packet.data(),n,key.data(),plain.data());if(count!=7||std::memcmp(plain.data(),expected.data(),7)){server_ok=false;break;}
  request_bytes+=n;const auto reply_size=C::aes128_cbc_encrypt_envelope(plain.data(),7,key.data(),iv.data(),reply.data());if(sendto(server,reinterpret_cast<const char*>(reply.data()),reply_size,0,reinterpret_cast<const sockaddr*>(&source),source_size)!=reply_size){server_ok=false;break;}++replies;
 }});
 D::Runtime runtime;D::Exchange exchange;D::nbnet::State protocol;D::Counter clock;LARGE_INTEGER frequency;QueryPerformanceFrequency(&frequency);clock.ticks_per_ms=frequency.QuadPart/1000;runtime.ticks_per_ms=clock.ticks_per_ms;D::reset_dispatch(runtime.driver);
 Notices notices;D::Environment environment{&notices,Notices::toast,nullptr};std::uint8_t pending=0;N::Context context{runtime,exchange,protocol,clock,environment,iv,{GetProcessHeap(),allocate,release},&notices,Notices::message,&pending};
 const auto port=std::to_string(ntohs(endpoint.sin_port));std::strcpy(context.saved_ip.data(),"127.0.0.1");std::strcpy(context.saved_port.data(),port.c_str());std::strcpy(context.saved_password.data(),"AB12CD34");
 const auto result=N::connect(context,context.saved_ip.data(),context.saved_port.data(),context.saved_password.data());bool consumer_ok=result==1&&runtime.status.connected&&runtime.status.value==8&&N::uses_nbnet_dispatch(context);int reconnected=-999;
 if(consumer_ok){auto& d=runtime.driver;consumer_ok=d.move(d.user,static_cast<std::uint16_t>(-19),31)==0&&d.check(d.user,1)==1;consumer_ok=consumer_ok&&d.right_button(d.user,1)==0&&d.check(d.user,1)==1;consumer_ok=consumer_ok&&d.operation_e0(d.user,static_cast<std::uint16_t>(-1))==0&&d.check(d.user,1)==1;if(consumer_ok)reconnected=d.reconnect(d.user);consumer_ok=consumer_ok&&reconnected==1&&N::uses_nbnet_dispatch(context)&&runtime.status.value==8;}
 worker.join();const bool pass=consumer_ok&&server_ok&&replies==15&&notices.count==6;
 if(runtime.transport.socket!=INVALID_SOCKET)closesocket(runtime.transport.socket);closesocket(server);WSACleanup();
 std::cout<<"{\"status\":\""<<(pass?"PASS":"FAIL")<<"\",\"connect_result\":"<<result<<",\"reconnect_result\":"<<reconnected<<",\"device_type\":"<<(runtime.status.value&255)<<",\"handshake_requests\":6,\"bound_consumer_requests\":3,\"reconnect_requests\":6,\"roundtrips\":"<<replies<<",\"request_bytes\":"<<request_bytes<<",\"notices\":"<<notices.count<<",\"only_loopback\":true,\"whole_application\":false,\"physical_device\":false}\n";return pass?0:5;
}
