#include "device_datagram.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
namespace D=neptune::devices;
namespace {
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
struct Parser {std::vector<std::uint8_t> expected;int calls=0;bool reject=false;static std::int32_t parse(void* user,const std::uint8_t* bytes,std::int32_t length){auto& p=*static_cast<Parser*>(user);require(length==static_cast<int>(p.expected.size())&&!std::memcmp(bytes,p.expected.data(),p.expected.size()),"reply content mismatch");++p.calls;return p.reject?-1:0;}};
}
int main(){SOCKET server=INVALID_SOCKET;D::Transport transport;int startups=0;try{
    WSADATA ws{};require(WSAStartup(0x202,&ws)==0,"server WSAStartup");++startups;
    server=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);require(server!=INVALID_SOCKET,"server socket");
    sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);require(bind(server,reinterpret_cast<sockaddr*>(&address),16)==0,"loopback bind");int size=16;require(getsockname(server,reinterpret_cast<sockaddr*>(&address),&size)==0,"bound endpoint");
    DWORD timeout=1000;require(setsockopt(server,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout))==0,"receive timeout");
    D::Exchange state;const auto port=std::to_string(ntohs(address.sin_port));require(D::open_datagram(transport,state,"127.0.0.1",port.c_str())==0,"client open_datagram");++startups;
    LARGE_INTEGER frequency{};require(QueryPerformanceFrequency(&frequency)!=0,"performance frequency");D::Counter clock;clock.ticks_per_ms=frequency.QuadPart/1000;require(clock.ticks_per_ms!=0,"counter divisor");Parser parser;unsigned total=0;
    const unsigned lengths[]={1,2,7,16,31,127,511,1024};
    for(unsigned i=0;i<64;++i){parser.expected.resize(lengths[i%8]);for(unsigned j=0;j<parser.expected.size();++j)parser.expected[j]=static_cast<std::uint8_t>(i*29+j*17);parser.reject=i%9==8;
        require(sendto(transport.socket,reinterpret_cast<const char*>(parser.expected.data()),static_cast<int>(parser.expected.size()),0,reinterpret_cast<const sockaddr*>(&state.destination),16)==static_cast<int>(parser.expected.size()),"client sendto");
        sockaddr_in peer{};size=16;char received[1024];const auto count=recvfrom(server,received,1024,0,reinterpret_cast<sockaddr*>(&peer),&size);require(count==static_cast<int>(parser.expected.size())&&!std::memcmp(received,parser.expected.data(),count),"server receive content");require(peer.sin_addr.s_addr==htonl(INADDR_LOOPBACK),"nonlocal peer");
        state.awaiting_reply=1;state.sent_at=clock.now();state.interval=0;
        require(sendto(server,received,count,0,reinterpret_cast<const sockaddr*>(&peer),16)==count,"server sendto");
        const auto result=D::poll_datagram(transport,state,clock,1,Parser::parse,&parser);require(result==(parser.reject?-4:1),"client parser status");require(!state.awaiting_reply&&state.received==count,"client receive state");require(state.source.sin_addr.s_addr==htonl(INADDR_LOOPBACK)&&state.source.sin_port==address.sin_port,"client source endpoint");total+=count;
    }
    state.awaiting_reply=1;state.interval=0;state.sent_at=clock.now()-500001;require(D::poll_datagram(transport,state,clock,1,Parser::parse,&parser)==-5,"timeout result");require(state.awaiting_reply==1,"timeout ownership");
    state.awaiting_reply=0;require(D::poll_datagram(transport,state,clock,1,Parser::parse,&parser)==1,"idle result");require(parser.calls==64,"parser count");
    closesocket(transport.socket);transport.socket=INVALID_SOCKET;closesocket(server);server=INVALID_SOCKET;while(startups-->0)WSACleanup();
    std::cout<<"{\"status\":\"PASS\",\"peer\":\"127.0.0.1\",\"roundtrips\":64,\"payload_bytes\":"<<total<<",\"parser_calls\":"<<parser.calls<<",\"physical_device\":false,\"whole_application\":false}"<<std::endl;return 0;
}catch(const std::exception& ex){if(transport.socket!=INVALID_SOCKET)closesocket(transport.socket);if(server!=INVALID_SOCKET)closesocket(server);while(startups-->0)WSACleanup();std::cerr<<ex.what()<<": "<<WSAGetLastError()<<std::endl;return 1;}}
