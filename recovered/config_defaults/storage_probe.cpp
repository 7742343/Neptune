#include "config_storage.hpp"
#include <algorithm>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
using namespace neptune::config;
static std::string hex(const void* v,std::size_t n) {
    std::ostringstream s;s<<std::hex<<std::setfill('0');auto* p=static_cast<const unsigned char*>(v);
    for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(p[i]);
    return s.str();
}
struct Context {
    std::uint64_t file_size;
    bool open_ok,size_ok;
    std::uint32_t chunk,fail_call,zero_call,call=0,position=0;
    std::uint8_t* buffer=nullptr;
    std::vector<std::uint8_t> written;
    std::vector<std::string> events;
    bool removed=false;
    ~Context(){delete[] buffer;}
};
static FileHandle open(void* p,const void*,bool wide,bool write) {
    auto& c=*static_cast<Context*>(p);c.events.push_back(std::string("open:")+(wide?"W":"A")+":"+(write?"write":"read"));
    return c.open_ok?42:invalid_file;
}
static bool size(void* p,FileHandle,std::uint64_t* size) {
    auto& c=*static_cast<Context*>(p);c.events.push_back("size");*size=c.file_size;return c.size_ok;
}
static std::uint32_t count(Context& c,std::uint32_t requested) {
    ++c.call;
    if(c.call==c.fail_call || c.call==c.zero_call)return 0;
    return std::min(requested,c.chunk);
}
static bool read(void* p,FileHandle,void* data,std::uint32_t n,std::uint32_t* got) {
    auto& c=*static_cast<Context*>(p);*got=count(c,n);const bool ok=c.call!=c.fail_call;
    c.events.push_back("read:"+std::to_string(c.position)+":"+std::to_string(n)+":"+std::to_string(*got)+":"+(ok?"1":"0"));
    for(std::uint32_t i=0;i<*got;++i)static_cast<std::uint8_t*>(data)[i]=static_cast<std::uint8_t>((c.position+i)*29+7);
    c.position+=*got;return ok;
}
static bool write(void* p,FileHandle,const void* data,std::uint32_t n,std::uint32_t* put) {
    auto& c=*static_cast<Context*>(p);*put=count(c,n);const bool ok=c.call!=c.fail_call;
    c.events.push_back("write:"+std::to_string(c.position)+":"+std::to_string(n)+":"+std::to_string(*put)+":"+(ok?"1":"0"));
    const auto* b=static_cast<const std::uint8_t*>(data);c.written.insert(c.written.end(),b,b+*put);c.position+=*put;return ok;
}
static void close(void* p,FileHandle){static_cast<Context*>(p)->events.push_back("close");}
static void remove(void* p,const char*){auto& c=*static_cast<Context*>(p);c.events.push_back("remove");c.removed=true;}
static std::uint8_t* allocate(void* p,std::size_t n) {
    auto& c=*static_cast<Context*>(p);c.events.push_back("allocate:"+std::to_string(n));c.buffer=new std::uint8_t[n];std::memset(c.buffer,0xa5,n);return c.buffer;
}
static void release(void* p,std::uint8_t* b) {
    auto& c=*static_cast<Context*>(p);if(b!=c.buffer)throw 2;c.events.push_back("release");delete[] c.buffer;c.buffer=nullptr;
}
int main() {
    std::string id;unsigned mode,wide;
    while(std::cin>>id>>mode>>wide) {
        Context c{};std::cin>>c.file_size>>c.open_ok>>c.size_ok>>c.chunk>>c.fail_call>>c.zero_call;
        const FileApi api{&c,open,size,read,write,close,remove,allocate,release};
        auto* result=reinterpret_cast<std::uint8_t*>(0x12345678);std::uint32_t length=0x11223344;bool ok;
        std::vector<std::uint8_t> bytes;
        if(mode) {
            bytes.resize(static_cast<std::size_t>(c.file_size));for(std::size_t i=0;i<bytes.size();++i)bytes[i]=static_cast<std::uint8_t>(i*29+7);
            ok=write_whole_file(api,"test.bin",bytes.data(),static_cast<std::uint32_t>(bytes.size()));
        } else ok=read_whole_file(api,wide?static_cast<const void*>(u"test.bin"):static_cast<const void*>("test.bin"),wide!=0,result,length);
        std::cout<<"{\"id\":\""<<id<<"\",\"ok\":"<<(ok?"true":"false")<<",\"size\":"<<length<<",\"output_changed\":"<<(result!=reinterpret_cast<std::uint8_t*>(0x12345678)?"true":"false")<<",\"bytes\":\""<<(!mode&&ok?hex(result,length):hex(c.written.data(),c.written.size()))<<"\",\"removed\":"<<(c.removed?"true":"false")<<",\"events\":[";
        for(std::size_t i=0;i<c.events.size();++i){if(i)std::cout<<',';std::cout<<'"'<<c.events[i]<<'"';}std::cout<<"]}\n";
    }
}
