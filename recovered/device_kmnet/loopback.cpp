#include "device_kmnet.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
namespace D=neptune::devices;namespace K=D::kmnet;
namespace {void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}}
int main(){SOCKET server=INVALID_SOCKET;D::Transport transport;int startups=0;try{
    WSADATA ws{};require(WSAStartup(0x202,&ws)==0,"server startup");++startups;server=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);require(server!=INVALID_SOCKET,"server socket");
    sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);require(bind(server,reinterpret_cast<sockaddr*>(&address),16)==0,"loopback bind");int size=16;require(getsockname(server,reinterpret_cast<sockaddr*>(&address),&size)==0,"server endpoint");
    DWORD timeout=1000;require(setsockopt(server,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout))==0,"receive timeout");D::Exchange exchange;const auto port=std::to_string(ntohs(address.sin_port));require(D::open_datagram(transport,exchange,"127.0.0.1",port.c_str())==0,"client startup");++startups;
    LARGE_INTEGER frequency{};require(QueryPerformanceFrequency(&frequency)!=0,"frequency");D::Counter counter;counter.ticks_per_ms=frequency.QuadPart/1000;K::State state;K::Sender sender{transport,exchange,counter};unsigned bytes=0,accepted=0,rejected=0;
    for(unsigned iteration=0;iteration<72;++iteration){const auto mode=iteration%8;int result=-1;
        switch(mode){case 0:result=K::initialize(state,"1A2B3C4D",sender);break;case 1:result=K::set_button0(state,1,sender);break;case 2:result=K::set_mask0(state,1,sender);break;case 3:result=K::move(state,0xffff,0x8000,sender);break;case 4:result=K::set_button1(state,1,sender);break;case 5:result=K::set_argument(state,0x12,0x345678,sender);break;case 6:result=K::wheel(state,0xffff,sender);break;case 7:result=K::query(state,sender);break;}
        require(result==0&&exchange.awaiting_reply==1,"send state");unsigned char packet[1024];sockaddr_in peer{};size=16;const auto length=recvfrom(server,reinterpret_cast<char*>(packet),1024,0,reinterpret_cast<sockaddr*>(&peer),&size);const bool extended=mode==1||mode==3||mode==4||mode==6;require(length==(extended?72:16),"packet size");require(!std::memcmp(packet,&state.packet,16),"header bytes");require(peer.sin_addr.s_addr==htonl(INADDR_LOOPBACK),"nonlocal peer");bytes+=length;
        if(mode==3){std::int32_t xy[2];std::memcpy(xy,packet+20,8);require(xy[0]==-1&&xy[1]==-32768&&state.packet.x==0&&state.packet.y==0,"movement reset timing");}
        if(mode==6){std::int32_t wheel;std::memcpy(&wheel,packet+28,4);require(wheel==-1&&state.packet.wheel==0,"wheel reset timing");}
        const auto kind=iteration%3;int reply_length=16;if(kind==0){std::memset(packet,0,4);reply_length=4;}else if(kind==2)packet[8]^=1;
        require(sendto(server,reinterpret_cast<const char*>(packet),reply_length,0,reinterpret_cast<sockaddr*>(&peer),16)==reply_length,"reply send");result=K::check(state,transport,exchange,counter,1);require(result==(kind==2?-4:1),"reply consumer");require(exchange.awaiting_reply==0,"reply ownership");if(kind==2)++rejected;else ++accepted;
    }
    closesocket(transport.socket);transport.socket=INVALID_SOCKET;closesocket(server);server=INVALID_SOCKET;while(startups-->0)WSACleanup();std::cout<<"{\"status\":\"PASS\",\"peer\":\"127.0.0.1\",\"roundtrips\":72,\"request_bytes\":"<<bytes<<",\"accepted\":"<<accepted<<",\"rejected\":"<<rejected<<",\"whole_application\":false,\"physical_device\":false}"<<std::endl;return 0;
}catch(const std::exception& ex){if(transport.socket!=INVALID_SOCKET)closesocket(transport.socket);if(server!=INVALID_SOCKET)closesocket(server);while(startups-->0)WSACleanup();std::cerr<<ex.what()<<std::endl;return 1;}}
