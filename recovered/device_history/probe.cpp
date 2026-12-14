#include "device_history.hpp"
#include <algorithm>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace H=neptune::devices::history;
namespace {
struct Reader{const unsigned char* p;std::size_t n;void read(void* d,std::size_t l){if(l>n)throw std::runtime_error("input");std::memcpy(d,p,l);p+=l;n-=l;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}};
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
struct Effects {
 std::array<std::uint8_t,33> history;std::int32_t first_result,second_result;std::uint8_t found,write_success;unsigned attempts=0;std::vector<std::string> events;
 static bool read(void* p,const char* name,void* output,std::uint32_t size,bool exact){auto& e=*static_cast<Effects*>(p);e.events.push_back(std::string("read:")+name+":"+std::to_string(size)+":"+std::to_string(exact));if(e.found)std::memcpy(output,e.history.data(),size);return e.found!=0;}
 static bool write(void* p,const char* name,const void* data,std::uint32_t size){auto& e=*static_cast<Effects*>(p);e.events.push_back(std::string("write:")+name+":"+hex(data,size));return e.write_success!=0;}
 static std::int32_t connect(void* p,const char* ip,const char* port,const char* credential){auto& e=*static_cast<Effects*>(p);e.events.push_back("connect:"+hex(ip,std::strlen(ip))+":"+hex(port,std::strlen(port))+":"+hex(credential,std::strlen(credential)));return e.attempts++?e.second_result:e.first_result;}
};
}
extern "C" __declspec(dllexport) int device_history_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
 Reader in{static_cast<const unsigned char*>(input),size};const auto mode=in.get<std::uint32_t>();Effects e{};e.first_result=in.get<std::int32_t>();e.second_result=in.get<std::int32_t>();e.found=in.get<std::uint8_t>();e.write_success=in.get<std::uint8_t>();char ip[64],port[64],credential[16];in.read(ip,64);in.read(port,64);in.read(credential,16);in.read(e.history.data(),33);
 neptune::devices::ConnectionSettings settings;in.read(settings.saved.data(),33);in.read(&settings.fields,62);H::Scratch scratch;in.read(scratch.from_registry.data(),33);in.read(scratch.pending_write.data(),33);if(in.n||ip[63]||port[63]||credential[15])return 1;
 int result=0;switch(mode){case 0:result=H::try_endpoint(settings,{&e,Effects::read,Effects::write,Effects::connect},"kmbox_history_catbox",ip,port,credential,scratch);break;case 1:result=H::ipv4(ip);break;case 2:result=H::port(port);break;case 3:result=H::compare_serial_names(ip,port);break;case 4:result=H::ipv4(nullptr);break;case 5:result=H::port(nullptr);break;default:return 1;}
 std::ostringstream out;out<<"{\"return\":"<<result<<",\"saved\":\""<<hex(settings.saved.data(),33)<<"\",\"fields\":\""<<hex(&settings.fields,62)<<"\",\"events\":[";for(std::size_t i=0;i<e.events.size();++i){if(i)out<<',';out<<'"'<<e.events[i]<<'"';}out<<"]}";const auto text=out.str();if(text.size()+1>capacity)return 2;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 3;}}
