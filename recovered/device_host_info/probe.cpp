#include "device_host_info.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace H=neptune::devices::host_info;namespace P=neptune::recovered;
namespace {
struct Reader{const unsigned char* p;std::size_t n;void read(void* d,std::size_t l){if(l>n)throw std::runtime_error("input");std::memcpy(d,p,l);p+=l;n-=l;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}std::string text(){const auto l=get<std::uint32_t>();std::string s(l,0);read(s.data(),l);return s;}};
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
struct Address{std::uint32_t family,ip,prefix;};struct Adapter{std::uint64_t speed;std::string description;std::vector<Address> addresses;};
struct Process{std::uint32_t pid;std::string name;};
struct Effects{
 std::uint32_t flags,target,first,second;std::int32_t pton_result,narrow_query,narrow_fill;std::uint64_t snapshot;std::vector<Adapter> adapters;std::vector<MIB_UDPROW_OWNER_PID> udp;std::vector<Process> processes;std::vector<unsigned char> memory;std::vector<std::string> events;std::size_t index=0;static Effects* active;
 static void* allocate(void*,std::uint32_t size){auto& e=*active;e.events.push_back("allocate:"+std::to_string(size));if(e.flags&4)return nullptr;e.memory.assign(size,0);return e.memory.data();}
 static void release(void*,void*){active->events.push_back("release");}
 static int WSAAPI pton(int family,const char*,void* addr){auto& e=*active;e.events.push_back("pton:"+std::to_string(family));std::memcpy(addr,&e.target,4);return e.pton_result;}
 static ULONG WINAPI adapters_api(ULONG family,ULONG flags,void*,IP_ADAPTER_ADDRESSES* out,ULONG* size){
  auto& e=*active;e.events.push_back(std::string("adapters:")+(out?"fill":"query")+":"+std::to_string(family)+":"+std::to_string(flags));*size=16384;
  if(out&&e.second==0){
   auto* raw=reinterpret_cast<unsigned char*>(out);std::memset(raw,0,16384);
   for(std::size_t i=0;i<e.adapters.size();++i){const auto& row=e.adapters[i];auto* a=reinterpret_cast<IP_ADAPTER_ADDRESSES*>(raw+i*4096);a->Next=i+1<e.adapters.size()?reinterpret_cast<IP_ADAPTER_ADDRESSES*>(raw+(i+1)*4096):nullptr;a->TransmitLinkSpeed=row.speed;a->Description=reinterpret_cast<wchar_t*>(raw+i*4096+512);
    for(std::size_t k=0;k<row.description.size();++k)a->Description[k]=static_cast<unsigned char>(row.description[k]);
    a->FirstUnicastAddress=row.addresses.empty()?nullptr:reinterpret_cast<IP_ADAPTER_UNICAST_ADDRESS*>(raw+i*4096+1024);
    for(std::size_t j=0;j<row.addresses.size();++j){auto* u=reinterpret_cast<IP_ADAPTER_UNICAST_ADDRESS*>(raw+i*4096+1024+j*256);u->Next=j+1<row.addresses.size()?reinterpret_cast<IP_ADAPTER_UNICAST_ADDRESS*>(raw+i*4096+1024+(j+1)*256):nullptr;u->OnLinkPrefixLength=static_cast<UINT8>(row.addresses[j].prefix);auto* sa=reinterpret_cast<sockaddr_in*>(raw+i*4096+1152+j*256);sa->sin_family=static_cast<ADDRESS_FAMILY>(row.addresses[j].family);sa->sin_addr.S_un.S_addr=row.addresses[j].ip;u->Address.lpSockaddr=reinterpret_cast<sockaddr*>(sa);u->Address.iSockaddrLength=16;}
   }
  }return out?e.second:e.first;
 }
 static DWORD WINAPI udp_api(void* out,DWORD* size,BOOL order,ULONG family,UDP_TABLE_CLASS kind,ULONG reserved){auto& e=*active;e.events.push_back(std::string("udp:")+(out?"fill":"query")+":"+std::to_string(order)+":"+std::to_string(family)+":"+std::to_string(kind)+":"+std::to_string(reserved));*size=16384;if(out&&e.second==0){auto* t=static_cast<MIB_UDPTABLE_OWNER_PID*>(out);t->dwNumEntries=static_cast<DWORD>(e.udp.size());std::memcpy(t->table,e.udp.data(),e.udp.size()*sizeof(MIB_UDPROW_OWNER_PID));}return out?e.second:e.first;}
 static u_long WSAAPI net32(u_long v){active->events.push_back("net32:"+std::to_string(v));return ::htonl(v);}
 static u_short WSAAPI net16(u_short v){active->events.push_back("net16:"+std::to_string(v));return ::htons(v);}
 static int WINAPI narrow(UINT,DWORD,LPCWCH text,int length,LPSTR out,int capacity,LPCCH,LPBOOL){auto& e=*active;e.events.push_back(std::string("narrow:")+(out?"fill":"query")+":"+std::to_string(length)+":"+std::to_string(capacity));const auto result=out?e.narrow_fill:e.narrow_query;if(out&&result){for(int i=0;i<length&&i<capacity;++i)out[i]=static_cast<char>(text[i]);}return result<0?length:result;}
 static std::uint64_t snap(void*,std::uint32_t flags,std::uint32_t pid){active->events.push_back("snapshot:"+std::to_string(flags)+":"+std::to_string(pid));return active->snapshot;}
 static std::int32_t entry(bool first,P::ProcessEntry64* out){auto& e=*active;e.events.push_back(first?"first":"next");if(first)e.index=0;else ++e.index;if(e.index>=e.processes.size())return 0;const auto& row=e.processes[e.index];out->process_id=row.pid;out->executable_name.fill(0);for(std::size_t i=0;i<row.name.size();++i)out->executable_name[i]=static_cast<unsigned char>(row.name[i]);return 1;}
 static std::int32_t first_process(void*,std::uint64_t,P::ProcessEntry64* out){return entry(true,out);}static std::int32_t next_process(void*,std::uint64_t,P::ProcessEntry64* out){return entry(false,out);}
 static std::int32_t close(void*,std::uint64_t handle){active->events.push_back("close:"+std::to_string(handle));return 1;}
};Effects* Effects::active=nullptr;
}
extern "C" __declspec(dllexport) int host_info_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
 Reader in{static_cast<const unsigned char*>(input),size};if(in.get<std::uint32_t>()!=0x4849504e)return 1;const auto mode=in.get<std::uint32_t>();Effects e{};Effects::active=&e;e.flags=in.get<std::uint32_t>();const auto cap=in.get<std::uint32_t>(),port=in.get<std::uint32_t>();e.pton_result=in.get<std::int32_t>();e.target=in.get<std::uint32_t>();e.first=in.get<std::uint32_t>();e.second=in.get<std::uint32_t>();e.narrow_query=in.get<std::int32_t>();e.narrow_fill=in.get<std::int32_t>();auto speed=in.get<std::uint64_t>();e.snapshot=in.get<std::uint64_t>();const auto pid=in.get<std::uint32_t>(),hash=in.get<std::uint32_t>();
 for(auto n=in.get<std::uint32_t>();n;--n){Adapter a;a.speed=in.get<std::uint64_t>();a.description=in.text();for(auto k=in.get<std::uint32_t>();k;--k)a.addresses.push_back({in.get<std::uint32_t>(),in.get<std::uint32_t>(),in.get<std::uint32_t>()});e.adapters.push_back(a);}
 for(auto n=in.get<std::uint32_t>();n;--n)e.udp.push_back({in.get<DWORD>(),in.get<DWORD>(),in.get<DWORD>()});
 for(auto n=in.get<std::uint32_t>();n;--n){auto p=in.get<std::uint32_t>();e.processes.push_back({p,in.text()});}if(in.n||cap>64)return 2;
 H::Api api{nullptr,Effects::allocate,Effects::release};api.pton=Effects::pton;api.adapters=Effects::adapters_api;api.udp_table=Effects::udp_api;api.network32=Effects::net32;api.network16=Effects::net16;api.narrow=Effects::narrow;char description[64];std::memset(description,0xa5,64);const char* ip=e.flags&1?nullptr:"192.168.2.188";std::uint32_t result;
 if(mode==0)result=H::adapter_for_ipv4(ip,e.flags&2?nullptr:description,cap,&speed,api);
 else if(mode==1)result=H::udp_owner(ip,static_cast<std::uint16_t>(port),api);
 else if(mode==2){P::ProcessLookupEnvironment p{nullptr,Effects::snap,Effects::first_process,Effects::next_process,Effects::close};result=H::process_matches(pid,hash,p);}else return 2;
 std::ostringstream out;out<<"{\"return\":"<<result<<",\"description\":\""<<hex(description,64)<<"\",\"speed\":"<<speed<<",\"events\":[";for(std::size_t i=0;i<e.events.size();++i){if(i)out<<',';out<<'"'<<e.events[i]<<'"';}out<<"]}";const auto text=out.str();if(text.size()+1>capacity)return 3;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 4;}}
