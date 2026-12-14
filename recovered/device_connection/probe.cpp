#include "device_connection.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace D=neptune::devices;
namespace {
std::string hex(const void* data,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(data)[i]);return s.str();}
struct Reader{const unsigned char* p;std::size_t n;void read(void* dst,std::size_t size){if(size>n)throw std::runtime_error("short input");std::memcpy(dst,p,size);p+=size;n-=size;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}};
struct Effects{
    D::Runtime* runtime;D::ConnectionSettings* settings;bool found;std::uint64_t handle;std::array<unsigned char,33> registry;std::vector<std::string> events;static Effects* active;
    std::string snapshot(){return std::to_string(settings->first_load)+":"+std::to_string(runtime->testing_lock.load())+":"+std::to_string(runtime->status.value);}
    static bool read(void* p,const char* name,void* out,std::uint32_t size,bool exact){auto& e=*static_cast<Effects*>(p);if(std::strcmp(name,"kmboxnet_data") || size!=33 || !exact)throw std::runtime_error("wrong registry contract");e.events.push_back("read:"+std::string(name)+":"+std::to_string(size)+":"+std::to_string(exact)+":"+e.snapshot());if(e.found)std::memcpy(out,e.registry.data(),33);return e.found;}
    static std::uintptr_t launch(void* p,std::uint8_t initial){auto& e=*static_cast<Effects*>(p);e.events.push_back("launch:"+std::to_string(initial)+":"+e.snapshot());return e.handle;}
    static BOOL WINAPI close(HANDLE handle){auto& e=*active;e.events.push_back("close:"+std::to_string(reinterpret_cast<std::uintptr_t>(handle))+":"+e.snapshot());return FALSE;}
};
Effects* Effects::active=nullptr;
}
extern "C" __declspec(dllexport) int connection_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
    Reader in{static_cast<const unsigned char*>(input),size};if(in.get<std::uint32_t>()!=0x434e5054)return 1;
    D::Runtime r{};D::ConnectionSettings settings;Effects e{};e.runtime=&r;e.settings=&settings;Effects::active=&e;
    settings.first_load=in.get<std::uint8_t>();e.found=in.get<std::uint8_t>()!=0;r.status.connected=in.get<std::uint8_t>();r.status.testing=in.get<std::uint8_t>();r.testing_lock.store(in.get<std::uint64_t>());r.status.value=in.get<std::uint16_t>();r.status.buffer_index=in.get<std::uint32_t>();e.handle=in.get<std::uint64_t>();
    in.read(settings.saved.data(),33);in.read(&settings.fields,62);in.read(e.registry.data(),33);if(in.n)return 2;
    std::memset(r.status.buffers,0xa5,sizeof(r.status.buffers));for(unsigned i=0;i<13;++i)r.status.displayed[i].store(r.status.buffers[i][r.status.buffer_index]);
    D::Environment env{&e,nullptr,nullptr};env.close_handle=Effects::close;
    D::request_connection(r,settings,env,{&e,Effects::read,Effects::launch});
    std::ostringstream out;out<<"{\"first\":"<<unsigned(settings.first_load)<<",\"lock\":"<<r.testing_lock.load()<<",\"value\":"<<r.status.value<<",\"connected\":"<<unsigned(r.status.connected)<<",\"testing\":"<<unsigned(r.status.testing)<<",\"index\":"<<r.status.buffer_index<<",\"reset\":"<<unsigned(D::is_reset_dispatch(r.driver))<<",\"saved\":\""<<hex(settings.saved.data(),33)<<"\",\"fields\":\""<<hex(&settings.fields,62)<<"\",\"buffers\":\""<<hex(r.status.buffers,sizeof(r.status.buffers))<<"\",\"events\":[";
    for(std::size_t i=0;i<e.events.size();++i){if(i)out<<',';out<<'"'<<e.events[i]<<'"';}out<<"]}";const auto text=out.str();if(text.size()+1>capacity)return 3;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 4;}}
