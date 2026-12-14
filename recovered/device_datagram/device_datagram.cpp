#include "device_datagram.hpp"
#include <cstring>
#include <immintrin.h>
namespace neptune::devices {
namespace {
std::int64_t signed_bits(std::uint64_t v){std::int64_t result;std::memcpy(&result,&v,8);return result;}
std::int64_t elapsed(std::int64_t now,std::int64_t start){return signed_bits(static_cast<std::uint64_t>(now)-static_cast<std::uint64_t>(start));}
}
std::int64_t Counter::now()const{
    LARGE_INTEGER value;query(&value);
    return signed_bits(static_cast<std::uint64_t>(value.QuadPart)*10000u)/ticks_per_ms;
}
std::int32_t open_datagram(Transport& transport,Exchange& state,const char* ip,const char* port,const DatagramApi& api){
    WSADATA data;
    if(api.startup(0x202,&data)!=0)return -1;
    if(LOBYTE(data.wVersion)!=2 || HIBYTE(data.wVersion)!=2)return -2;
    transport.socket=api.socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(transport.socket==INVALID_SOCKET)return -3;
    u_long nonblocking=1;
    if(api.ioctl(transport.socket,FIONBIO,&nonblocking)==SOCKET_ERROR)return -4;
    if(api.pton(AF_INET,ip,&state.destination.sin_addr)!=1)return -5;
    state.destination.sin_family=AF_INET;
    state.destination.sin_port=api.to_network(static_cast<u_short>(api.parse_port(port)));
    state.awaiting_reply=0;state.received=0;state.interval=0;
    return 0;
}
std::int32_t poll_datagram(Transport& transport,Exchange& state,const Counter& clock,std::uint8_t wait,ReplyParser parse,void* user,const DatagramApi& api){
    if(!state.awaiting_reply)return 1;
    if(!wait && state.interval && elapsed(clock.now(),state.sent_at)<state.interval)return 0;
    for(;;){
        int source_size=sizeof(sockaddr_in);
        state.received=api.receive(transport.socket,reinterpret_cast<char*>(state.bytes.data()),1024,0,reinterpret_cast<sockaddr*>(&state.source),&source_size);
        if(state.received>0)break;
        if(api.last_error()!=WSAEWOULDBLOCK)return -6;
        if(elapsed(clock.now(),state.sent_at)>500000)return -5;
        if(!wait)return 0;
        _mm_pause();
    }
    state.awaiting_reply=0;
    if(parse(user,state.bytes.data(),state.received)<0)return -4;
    if(wait && state.interval){
        while(elapsed(clock.now(),state.sent_at)<state.interval)_mm_pause();
    }
    return 1;
}
}
