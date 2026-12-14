#include "device_runtime.hpp"
#include "../config_defaults/win32_storage.hpp"
#include "../device_dhz/dhz_labels.hpp"
#include "../device_movement/device_labels.hpp"
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
namespace D=neptune::devices;
namespace C=neptune::config;
namespace R=neptune::recovered;
namespace {
struct Evidence {
    R::StartupEnvironment registry;
    std::vector<std::u16string> notices;
    std::vector<DWORD> notice_threads;
    unsigned messages=0;
    static bool read(void* p,const char* k,void* d,std::uint32_t n,bool exact) {
        return R::read_binary_setting_inferred(static_cast<Evidence*>(p)->registry,R::RegistryArea::neptune,k,d,n,exact);
    }
    static bool write(void* p,const char* k,const void* d,std::uint32_t n) {
        return R::write_binary_setting_inferred(static_cast<Evidence*>(p)->registry,R::RegistryArea::neptune,k,d,n);
    }
    static bool erase(void* p,const char* k) {
        auto& r=static_cast<Evidence*>(p)->registry;
        return r.delete_value(r.context,R::RegistryArea::neptune,k)==ERROR_SUCCESS;
    }
    static void toast(void* p,const char16_t* s,const std::uint64_t*,std::uint32_t) {
        auto& e=*static_cast<Evidence*>(p);e.notices.emplace_back(s);e.notice_threads.push_back(GetCurrentThreadId());
    }
    static void message(void* p,std::uint8_t,const char16_t*) {++static_cast<Evidence*>(p)->messages;}
};
[[noreturn]] void oom(std::size_t) {ExitProcess(81);}
void* allocate(void*,std::uint32_t n) {auto* p=HeapAlloc(GetProcessHeap(),0,n);if(!p)oom(n);return p;}
void release(void*,void* p) {HeapFree(GetProcessHeap(),0,p);}
bool completed(std::uintptr_t value,DWORD& id) {
    const auto h=reinterpret_cast<HANDLE>(value);if(!h)return false;
    id=GetThreadId(h);DWORD code=99;
    const auto wait=WaitForSingleObject(h,6000);
    const bool pass=wait==WAIT_OBJECT_0&&GetExitCodeThread(h,&code)&&code==0;
    CloseHandle(h);return pass;
}
}
int main() {
    char computer[256]{};DWORD length=sizeof(computer);
    if(!GetComputerNameA(computer,&length)||std::string(computer)!="PC-20260922EB2")return 90;
    const auto key="Software\\NeptuneRecoveryTests\\DeviceRuntime-"+std::to_string(GetCurrentProcessId());
    HKEY created=nullptr;DWORD disposition=0;
    if(RegCreateKeyExA(HKEY_CURRENT_USER,key.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&created,&disposition)!=ERROR_SUCCESS||disposition!=REG_CREATED_NEW_KEY)return 91;
    RegCloseKey(created);
    C::Win32StorageContext storage{GetProcessHeap(),HKEY_CURRENT_USER,key.c_str(),oom};
    Evidence evidence{C::make_win32_config_registry(storage),{},{},0};
    WSADATA ws{};if(WSAStartup(0x202,&ws))return 1;
    const SOCKET server=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(server==INVALID_SOCKET)return 2;
    DWORD timeout=6000;setsockopt(server,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));
    sockaddr_in endpoint{};endpoint.sin_family=AF_INET;endpoint.sin_addr.S_un.S_addr=htonl(INADDR_LOOPBACK);
    if(bind(server,reinterpret_cast<sockaddr*>(&endpoint),sizeof(endpoint)))return 3;
    int endpoint_size=sizeof(endpoint);if(getsockname(server,reinterpret_cast<sockaddr*>(&endpoint),&endpoint_size))return 4;
    const std::vector<std::string> handshake{"move(1,1)","left(0)","mask_left(0)","right(0)","wheel(0)"};
    auto commands=handshake;
    commands.insert(commands.end(),{"left(1)","mask_left(1)","move(-19,31)","right(1)","wheel(-1)"});
    commands.insert(commands.end(),handshake.begin(),handshake.end());
    unsigned replies=0;bool server_ok=true;
    std::thread server_worker([&]{for(const auto& expected:commands){
        std::array<char,1024> packet{};sockaddr_in source{};int source_size=sizeof(source);
        const auto n=recvfrom(server,packet.data(),static_cast<int>(packet.size()),0,reinterpret_cast<sockaddr*>(&source),&source_size);
        auto encoded=expected;for(char& ch:encoded)if(ch>='a'&&ch<='z')ch=static_cast<char>('a'+(ch-'a'+17)%26);
        if(n!=static_cast<int>(encoded.size())||source.sin_addr.S_un.S_addr!=htonl(INADDR_LOOPBACK)||std::memcmp(packet.data(),encoded.data(),encoded.size())){server_ok=false;break;}
        if(sendto(server,expected.data(),static_cast<int>(expected.size()),0,reinterpret_cast<const sockaddr*>(&source),source_size)!=static_cast<int>(expected.size())){server_ok=false;break;}++replies;
    }});
    std::uint32_t language=0;std::uint8_t pending=0;std::array<std::uint8_t,16> iv{};
    LARGE_INTEGER frequency{};QueryPerformanceFrequency(&frequency);
    D::native_runtime::Owner owner({language,pending,iv,frequency.QuadPart/1000,{nullptr,allocate,release},
        R::make_win32_process_lookup_environment(),{&evidence,Evidence::read,Evidence::write,Evidence::erase},
        &evidence,Evidence::toast,Evidence::message});
    auto& runtime=owner.state();auto& settings=owner.settings();
    settings.first_load=0;settings.saved[1]=67;
    std::strcpy(reinterpret_cast<char*>(settings.saved.data()+2),"127.0.0.1");
    const auto port=std::to_string(ntohs(endpoint.sin_port));
    std::strcpy(reinterpret_cast<char*>(settings.saved.data()+18),port.c_str());
    std::strcpy(reinterpret_cast<char*>(settings.saved.data()+24),"17");D::fields_from_saved(settings);
    D::disconnect(runtime,owner.environment());runtime.testing_lock.store(1);
    // Exercise the production native thread adapter directly so the probe owns
    // its wait handle. B378's original close-handle behavior is tested elsewhere.
    const auto connection=owner.connection_environment();DWORD connect_id=0,reconnect_id=0;
    bool connected=completed(connection.launch_connect(connection.user,0),connect_id)&&runtime.status.connected&&runtime.status.value==9&&runtime.testing_lock.load()==0;
    auto& d=runtime.driver;bool operations=connected;
    if(operations)operations=d.operation_c8(d.user,1)==0&&d.check(d.user,1)==1;
    if(operations)operations=d.operation_d0(d.user,1)==0&&d.check(d.user,1)==1;
    if(operations)operations=d.move(d.user,static_cast<std::uint16_t>(-19),31)==0&&d.check(d.user,1)==1;
    if(operations)operations=d.right_button(d.user,1)==0&&d.check(d.user,1)==1;
    if(operations)operations=d.operation_e0(d.user,static_cast<std::uint16_t>(-1))==0&&d.check(d.user,1)==1;
    language=1;runtime.language=12; // Deliberately stale legacy field.
    runtime.reconnecting.store(1);const auto started=GetTickCount64();
    bool reconnected=false;
    if(operations){const auto& env=owner.environment();reconnected=completed(env.launch(env.user,D::ThreadKind::reconnect,d.reconnect,d.user),reconnect_id)&&runtime.reconnecting.load()==0&&runtime.status.connected&&runtime.status.value==9;}
    const auto milliseconds=GetTickCount64()-started;
    server_worker.join();
    std::array<std::uint8_t,33> saved{};
    const bool persisted=Evidence::read(&evidence,"kmboxnet_data",saved.data(),33,true)&&saved==settings.saved&&settings.saved[0]==1&&settings.saved[1]==67;
    const bool labels=evidence.notices.size()==7&&evidence.notices[0]==D::dhz_labels::notice_a[0]&&evidence.notices[1]==D::dhz_labels::notice_b[0]&&evidence.notices[2]==D::labels::retry_wait[1]&&evidence.notices[3]==D::dhz_labels::notice_a[1]&&evidence.notices[4]==D::dhz_labels::notice_b[1]&&evidence.notices[5]==D::labels::retry_success[1]&&evidence.notices[6]==D::labels::reconnect_advice[1];
    bool threads=connect_id!=0&&reconnect_id!=0&&evidence.notice_threads.size()==7;
    for(std::size_t i=0;threads&&i<evidence.notice_threads.size();++i)threads=evidence.notice_threads[i]==(i<2?connect_id:reconnect_id);
    const bool pass=connected&&operations&&reconnected&&milliseconds>=950&&labels&&threads&&persisted&&server_ok&&replies==15&&evidence.messages==0;
    D::disconnect(runtime,owner.environment());closesocket(server);WSACleanup();
    const auto cleanup=RegDeleteTreeA(HKEY_CURRENT_USER,key.c_str());
    std::cout<<"{\"status\":\""<<(pass&&cleanup==ERROR_SUCCESS?"PASS":"FAIL")<<"\",\"connected\":"<<connected<<",\"operations\":"<<operations<<",\"reconnected\":"<<reconnected<<",\"retry_milliseconds\":"<<milliseconds<<",\"roundtrips\":"<<replies<<",\"live_language\":"<<labels<<",\"worker_thread_ids_verified\":"<<threads<<",\"registry_persisted\":"<<persisted<<",\"temporary_registry_cleanup\":"<<(cleanup==ERROR_SUCCESS)<<",\"real_win32_threads\":true,\"loopback_only\":true,\"physical_device\":false,\"movement_worker_executed\":false,\"whole_application\":false}\n";
    return pass&&cleanup==ERROR_SUCCESS?0:5;
}
