#include "device_serial.hpp"
#include <cstring>
#include <immintrin.h>
namespace neptune::devices {
namespace {
std::int64_t elapsed(std::int64_t now,std::int64_t start){const auto bits=static_cast<std::uint64_t>(now)-static_cast<std::uint64_t>(start);std::int64_t value;std::memcpy(&value,&bits,8);return value;}
}
void close_serial(Transport& transport,const SerialApi& api){
    if(transport.serial!=INVALID_HANDLE_VALUE){
        if(transport.pending){api.cancel(transport.serial,&transport.overlapped);DWORD transferred=0;api.result(transport.serial,&transport.overlapped,&transferred,TRUE);transport.pending=0;}
        api.close(transport.serial);transport.serial=INVALID_HANDLE_VALUE;
    }
    if(transport.overlapped.hEvent){api.close(transport.overlapped.hEvent);transport.overlapped.hEvent=nullptr;}
}
std::int32_t open_serial(Transport& transport,Exchange& exchange,const char* path,std::uint32_t baud,std::int32_t overlapped,const SerialApi& api){
    exchange.awaiting_reply=0;transport.pending=0;exchange.received=0;exchange.interval=0;transport.overlapped={};
    transport.serial=api.open(path,GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,overlapped?FILE_FLAG_OVERLAPPED:0,nullptr);
    if(transport.serial==INVALID_HANDLE_VALUE)return -1;
    int error=0;
    if(overlapped&&!(transport.overlapped.hEvent=api.event(nullptr,FALSE,FALSE,nullptr)))error=-2;
    if(!error&&!api.setup(transport.serial,1024,1024))error=-3;
    if(!error){COMMTIMEOUTS timeouts{MAXDWORD,0,0,0,50};if(!api.timeouts(transport.serial,&timeouts))error=-4;}
    if(!error){DCB dcb{};dcb.DCBlength=sizeof(dcb);
        if(!api.get_state(transport.serial,&dcb))error=-5;
        else{
            dcb.BaudRate=baud;
            std::uint32_t flags;std::memcpy(&flags,reinterpret_cast<const char*>(&dcb)+8,4);flags=(flags&0xffff8481u)|1u;std::memcpy(reinterpret_cast<char*>(&dcb)+8,&flags,4);
            dcb.ByteSize=8;dcb.Parity=0;dcb.StopBits=0;
            if(!api.set_state(transport.serial,&dcb))error=-6;
        }
    }
    if(!error&&!api.purge(transport.serial,15))error=-7;
    if(error)close_serial(transport,api);
    return error;
}
std::int32_t send_serial(Transport& transport,Exchange& exchange,const Counter& clock,const void* bytes,std::uint32_t length,const SerialApi& api){
    exchange.sent_at=clock.now();DWORD transferred;
    if(!api.write(transport.serial,bytes,length,&transferred,&transport.overlapped)&&api.error()!=ERROR_IO_PENDING)return -1;
    if(!api.result(transport.serial,&transport.overlapped,&transferred,TRUE))return -2;
    if(transferred!=length)return -3;
    exchange.received=0;exchange.awaiting_reply=1;return 0;
}
std::int32_t poll_serial(Transport& transport,Exchange& exchange,SerialState& io,const Counter& clock,std::uint8_t wait,ReplyParser parse,void* user,const SerialApi& api){
    if(!exchange.awaiting_reply){
        if(exchange.interval&&elapsed(clock.now(),exchange.sent_at)<exchange.interval){if(!wait)return 0;while(elapsed(clock.now(),exchange.sent_at)<exchange.interval){_mm_pause();}}
        return 1;
    }
    if(!wait&&exchange.interval&&elapsed(clock.now(),exchange.sent_at)<exchange.interval)return 0;
    for(;;){
        bool process=false;
        if(!transport.pending){
            const std::uint32_t remaining=1023u-static_cast<std::uint32_t>(exchange.received);
            if(!remaining){exchange.awaiting_reply=0;return -8;}
            io.transferred=0;
            if(!api.read(transport.serial,exchange.bytes.data()+exchange.received,remaining,&io.transferred,&transport.overlapped)){
                if(api.error()!=ERROR_IO_PENDING)return -4;
                transport.pending=1;if(!wait)return 0;
                if(!api.result(transport.serial,&transport.overlapped,&io.transferred,TRUE))return -7;
                transport.pending=0;
            }
            process=true;
        }else{
            if(api.result(transport.serial,&transport.overlapped,&io.transferred,wait)){transport.pending=0;process=true;}
            else{if(api.error()!=ERROR_IO_INCOMPLETE)return -7;if(!wait)return 0;}
        }
        if(process&&io.transferred){
            const auto previous=exchange.received;exchange.received=static_cast<std::int32_t>(static_cast<std::uint32_t>(exchange.received)+io.transferred);
            for(std::uint32_t i=1;i<=io.transferred;++i){
                const auto result=parse(user,exchange.bytes.data(),static_cast<std::int32_t>(static_cast<std::uint32_t>(previous)+i));
                if(result>0){exchange.awaiting_reply=0;exchange.bytes[exchange.received]=0;if(wait&&exchange.interval)while(elapsed(clock.now(),exchange.sent_at)<exchange.interval){_mm_pause();}return 1;}
                if(result<0)return -6;
            }
        }
        if(elapsed(clock.now(),exchange.sent_at)>500000){exchange.bytes[exchange.received]=0;return -5;}
        if(!wait)return 0;
        _mm_pause();
    }
}
}
