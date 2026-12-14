#include "device_network_history.hpp"
#include "../device_movement/device_labels.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace D=neptune::devices;namespace N=D::network_history;
namespace {
struct Reader {const unsigned char* p;std::size_t n;void read(void* d,std::size_t l){if(l>n)throw std::runtime_error("input");std::memcpy(d,p,l);p+=l;n-=l;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}};
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
struct Effects {
 std::uint16_t status;std::array<std::int32_t,8> returns;std::array<std::uint8_t,8> types;std::array<std::uint8_t,6> found;std::array<std::array<std::uint8_t,33>,6> history;std::uint8_t write_success;std::size_t attempts=0;std::vector<std::string> events;
 static bool read(void* p,const char* name,void* out,std::uint32_t size,bool exact){auto& e=*static_cast<Effects*>(p);e.events.push_back(std::string("read:")+name+":"+std::to_string(size)+":"+std::to_string(exact));for(std::size_t i=0;i<6;++i)if(std::string(name)==std::string("kmbox_history_")+D::labels::device_names[i+1]){if(e.found[i])std::memcpy(out,e.history[i].data(),size);return e.found[i]!=0;}throw std::runtime_error("key");}
 static bool write(void* p,const char* name,const void* data,std::uint32_t size){auto& e=*static_cast<Effects*>(p);e.events.push_back(std::string("write:")+name+":"+hex(data,size));return e.write_success!=0;}
 static std::int32_t connect(void* p,const char* ip,const char* port,const char* uuid){auto& e=*static_cast<Effects*>(p);if(e.attempts>=8)throw std::runtime_error("attempts");e.events.push_back("connect:"+hex(ip,std::strlen(ip))+":"+hex(port,std::strlen(port))+":"+hex(uuid,std::strlen(uuid)));const auto i=e.attempts++;e.status=e.types[i];return e.returns[i];}
};
}
extern "C" __declspec(dllexport) int network_history_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
 Reader in{static_cast<const unsigned char*>(input),size};Effects e{};e.status=in.get<std::uint16_t>();in.read(e.returns.data(),32);in.read(e.types.data(),8);in.read(e.found.data(),6);e.write_success=in.get<std::uint8_t>();char ip[16],port[6],uuid[9];in.read(ip,16);in.read(port,6);in.read(uuid,9);in.read(e.history.data(),198);D::ConnectionSettings settings;in.read(settings.saved.data(),33);in.read(&settings.fields,62);N::Scratch scratch;in.read(scratch.record.data(),33);if(in.n||ip[15]||port[5]||uuid[8]||(e.status&255)>26)return 1;for(auto type:e.types)if(type>26)return 1;
 const bool result=N::try_endpoints(settings,{&e,Effects::read,Effects::write,Effects::connect},e.status,ip,port,uuid,scratch);
 std::ostringstream out;out<<"{\"return\":"<<unsigned(result)<<",\"status\":"<<e.status<<",\"saved\":\""<<hex(settings.saved.data(),33)<<"\",\"fields\":\""<<hex(&settings.fields,62)<<"\",\"record\":\""<<hex(scratch.record.data(),33)<<"\",\"events\":[";for(std::size_t i=0;i<e.events.size();++i){if(i)out<<',';out<<'"'<<e.events[i]<<'"';}out<<"]}";const auto text=out.str();if(text.size()+1>capacity)return 2;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 3;}}
