#include "device_host_info.hpp"
#include <cstring>
#include <cwchar>
namespace neptune::devices::host_info {
static_assert(offsetof(IP_ADAPTER_ADDRESSES,FirstUnicastAddress)==0x18);
static_assert(offsetof(IP_ADAPTER_ADDRESSES,Description)==0x40);
static_assert(offsetof(IP_ADAPTER_ADDRESSES,TransmitLinkSpeed)==0xb8);
static_assert(offsetof(IP_ADAPTER_UNICAST_ADDRESS,OnLinkPrefixLength)==0x38);
bool adapter_for_ipv4(const char* ip,char* description,std::uint32_t capacity,std::uint64_t* speed,const Api& api){
    if(!ip||!description||!capacity)return false;
    description[0]=0;*speed=0;IN_ADDR target;
    if(api.pton(AF_INET,ip,&target)!=1)return false;
    ULONG size=0;
    if(api.adapters(AF_INET,0,nullptr,nullptr,&size)!=ERROR_BUFFER_OVERFLOW)return false;
    auto* memory=static_cast<IP_ADAPTER_ADDRESSES*>(api.allocate(api.memory_context,size));
    if(!memory)return false;
    if(api.adapters(AF_INET,0,nullptr,memory,&size)!=NO_ERROR){api.release(api.memory_context,memory);return false;}
    bool found=false;
    for(auto* adapter=memory;adapter&&!found;adapter=adapter->Next){
        for(auto* item=adapter->FirstUnicastAddress;item;item=item->Next){
            if(item->Address.lpSockaddr->sa_family!=AF_INET)continue;
            const auto address=reinterpret_cast<const sockaddr_in*>(item->Address.lpSockaddr)->sin_addr.S_un.S_addr;
            std::uint32_t mask=0;
            if(item->OnLinkPrefixLength<=32)mask=api.network32(UINT32_MAX<<((32u-item->OnLinkPrefixLength)&31u));
            if((address&mask)!=(target.S_un.S_addr&mask))continue;
            *speed=adapter->TransmitLinkSpeed;
            const auto count=static_cast<int>(std::wcslen(adapter->Description));
            const auto length=api.narrow(CP_ACP,0,adapter->Description,count,nullptr,0,nullptr,nullptr);
            if(length&&static_cast<std::uint32_t>(length)<capacity){
                api.narrow(CP_ACP,0,adapter->Description,count,description,static_cast<int>(capacity),nullptr,nullptr);
                description[length]=0;found=true;
            }
            break; // first matching subnet in this adapter, even if conversion failed
        }
    }
    api.release(api.memory_context,memory);return found;
}
std::uint32_t udp_owner(const char* ip,std::uint16_t port,const Api& api){
    if(!ip||!port)return 0;
    IN_ADDR target;if(api.pton(AF_INET,ip,&target)!=1)return 0;
    ULONG size=0;
    if(api.udp_table(nullptr,&size,TRUE,AF_INET,UDP_TABLE_OWNER_PID,0)!=ERROR_INSUFFICIENT_BUFFER)return 0;
    auto* memory=static_cast<MIB_UDPTABLE_OWNER_PID*>(api.allocate(api.memory_context,size));if(!memory)return 0;
    std::uint32_t result=0;
    if(api.udp_table(memory,&size,TRUE,AF_INET,UDP_TABLE_OWNER_PID,0)==NO_ERROR){
        for(DWORD i=0;i<memory->dwNumEntries;++i){
            const auto& row=memory->table[i];
            if(api.network16(static_cast<std::uint16_t>(row.dwLocalPort))!=port)continue;
            const auto local=row.dwLocalAddr,wanted=target.S_un.S_addr;
            if(local==wanted||(wanted==0x0100007fu&&!local)||(!wanted&&local==0x0100007fu)){result=row.dwOwningPid;break;}
        }
    }
    api.release(api.memory_context,memory);return result;
}
bool process_matches(std::uint32_t pid,std::uint32_t name_hash,const neptune::recovered::ProcessLookupEnvironment& api){
    neptune::recovered::ProcessEntry64 entry{};entry.byte_size=sizeof(entry);
    const auto handle=api.create_snapshot(api.context,2,0);if(!handle||handle==UINT64_MAX)return false;
    bool found=false;
    for(auto more=api.first(api.context,handle,&entry);more;more=api.next(api.context,handle,&entry)){
        if(entry.process_id==pid&&(!name_hash||neptune::recovered::process_name_hash131_inferred(entry.executable_name.data())==name_hash)){found=true;break;}
    }
    api.close(api.context,handle);return found;
}
}
