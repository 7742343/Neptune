#include "device_host_info.hpp"
#include <iostream>
#include <string>
namespace H=neptune::devices::host_info;namespace P=neptune::recovered;
void* allocate(void* heap,std::uint32_t size){return HeapAlloc(heap,0,size);}
void release(void* heap,void* p){HeapFree(heap,0,p);}
int main(){
    char computer[256];DWORD length=sizeof(computer);if(!GetComputerNameA(computer,&length)||std::string(computer)!="PC-20260922EB2")return 90;
    WSADATA ws{};if(WSAStartup(0x202,&ws))return 1;
    H::Api api{GetProcessHeap(),allocate,release};SOCKET s=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(s==INVALID_SOCKET)return 2;
    sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.S_un.S_addr=htonl(INADDR_LOOPBACK);
    if(bind(s,reinterpret_cast<sockaddr*>(&address),sizeof(address)))return 3;
    int size=sizeof(address);if(getsockname(s,reinterpret_cast<sockaddr*>(&address),&size))return 4;
    const auto owner=H::udp_owner("127.0.0.1",ntohs(address.sin_port),api);const auto pid=GetCurrentProcessId();
    auto processes=P::make_win32_process_lookup_environment();wchar_t full[MAX_PATH];if(!GetModuleFileNameW(nullptr,full,MAX_PATH))return 5;const auto* name=wcsrchr(full,L'\\');name=name?name+1:full;
    const auto hash=P::process_name_hash131_inferred(reinterpret_cast<const std::uint16_t*>(name));
    const bool exact=H::process_matches(pid,hash,processes),wildcard=H::process_matches(pid,0,processes),reject=!H::process_matches(pid,hash^0x80000000u,processes);
    char description[256]{};std::uint64_t speed=0;const bool adapter=H::adapter_for_ipv4("127.0.0.1",description,sizeof(description),&speed,api);
    char invalid[64]="untouched";std::uint64_t invalid_speed=9;const bool invalid_rejected=!H::adapter_for_ipv4("invalid-ip",invalid,sizeof(invalid),&invalid_speed,api)&&invalid[0]==0&&invalid_speed==0;
    closesocket(s);WSACleanup();const bool pass=owner==pid&&exact&&wildcard&&reject&&adapter&&invalid_rejected;
    std::cout<<"{\"status\":\""<<(pass?"PASS":"FAIL")<<"\",\"udp_owner_matches_pid\":"<<(owner==pid)<<",\"process_exact\":"<<exact<<",\"process_wildcard\":"<<wildcard<<",\"process_reject\":"<<reject<<",\"loopback_adapter\":"<<adapter<<",\"invalid_address_rejected\":"<<invalid_rejected<<",\"adapter_speed\":"<<speed<<",\"whole_application\":false,\"physical_device\":false}\n";return pass?0:6;
}
