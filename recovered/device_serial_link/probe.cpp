#include "device_serial_link.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <string>
namespace D=neptune::devices;namespace S=D::serial_link;
namespace {
struct Input {std::uint32_t language,mode,notification;unsigned char device[128],timing[24],reply[1024],serial[80],handles[16];};
template<class T>T read(const unsigned char* bytes){T value;std::memcpy(&value,bytes,sizeof(value));return value;}
template<class T>T function(const void* value){T fn;static_assert(sizeof(fn)==sizeof(value));std::memcpy(&fn,&value,sizeof(fn));return fn;}
std::string hex(const void* data,std::size_t n){std::ostringstream out;out<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)out<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(data)[i]);return out.str();}
void(*observe_open)(const char*,std::uint32_t,std::int32_t)=nullptr;
std::int32_t opening(D::Transport& t,D::Exchange& x,const char* path,std::uint32_t baud,std::int32_t overlapped,const D::SerialApi& api){observe_open(path,baud,overlapped);return D::open_serial(t,x,path,baud,overlapped,api);}
}
extern "C" __declspec(dllexport) int serial_link_probe(const Input* input,const void* const* api,char* output,std::size_t capacity){try{
    if(input->language>=13||input->mode>2)return 1;
    D::Runtime r;D::Exchange x;D::SerialState io;D::Counter clock;
    D::reset_dispatch(r.driver);r.language=input->language;
    r.transport.pending=input->device[1];x.awaiting_reply=input->device[6];
    r.status.connected=input->device[18];r.status.testing=input->device[19];r.status.value=read<std::uint16_t>(input->device+20);
    x.sent_at=read<std::int64_t>(input->timing);x.interval=read<std::int64_t>(input->timing+8);x.received=read<std::int32_t>(input->timing+16);
    std::memcpy(x.bytes.data(),input->reply,1024);io.transferred=read<DWORD>(input->serial+4);
    r.transport.serial=reinterpret_cast<HANDLE>(read<std::uintptr_t>(input->handles));
    clock.query=function<decltype(clock.query)>(api[13]);
    D::Environment env{nullptr,function<decltype(D::Environment::toast)>(api[18]),nullptr};
    const auto pending=static_cast<std::uint8_t>(input->notification);
    S::Context c{r,x,io,clock,env,nullptr,function<void(*)(void*,std::uint8_t,const char16_t*)>(api[19]),&pending};
    observe_open=function<decltype(observe_open)>(api[20]);c.open=opening;
    std::memcpy(c.saved_path.data(),input->device+24,16);c.saved_baud=read<std::uint32_t>(input->device+40);c.saved_overlapped=read<std::int32_t>(input->device+44);c.saved_interval=read<std::int64_t>(input->device+48);c.binary.buttons=input->device[17];
    c.api.open=function<decltype(c.api.open)>(api[0]);c.api.event=function<decltype(c.api.event)>(api[1]);
    c.api.setup=function<decltype(c.api.setup)>(api[2]);c.api.timeouts=function<decltype(c.api.timeouts)>(api[3]);
    c.api.get_state=function<decltype(c.api.get_state)>(api[4]);c.api.set_state=function<decltype(c.api.set_state)>(api[5]);
    c.api.purge=function<decltype(c.api.purge)>(api[6]);c.api.write=function<decltype(c.api.write)>(api[7]);
    c.api.read=function<decltype(c.api.read)>(api[8]);c.api.error=function<decltype(c.api.error)>(api[9]);
    c.api.result=function<decltype(c.api.result)>(api[10]);c.api.cancel=function<decltype(c.api.cancel)>(api[11]);c.api.close=function<decltype(c.api.close)>(api[12]);
    c.enumeration.classes=function<decltype(c.enumeration.classes)>(api[14]);c.enumeration.next=function<decltype(c.enumeration.next)>(api[15]);
    c.enumeration.property=function<decltype(c.enumeration.property)>(api[16]);c.enumeration.destroy=function<decltype(c.enumeration.destroy)>(api[17]);
    auto result=input->mode==1?S::reconnect(c):S::connect(c);
    if(input->mode==2&&result>=0)result=S::reconnect(c);
    std::ostringstream out;out<<"{\"result\":"<<result<<",\"type\":"<<r.status.value<<",\"connected\":"<<unsigned(r.status.connected)<<",\"testing\":"<<unsigned(r.status.testing)
       <<",\"awaiting\":"<<unsigned(x.awaiting_reply)<<",\"pending\":"<<unsigned(r.transport.pending)<<",\"buttons\":"<<unsigned(c.binary.buttons)
       <<",\"serial\":"<<reinterpret_cast<std::uintptr_t>(r.transport.serial)<<",\"saved_path\":\""<<hex(c.saved_path.data(),16)<<"\",\"baud\":"<<c.saved_baud
       <<",\"overlapped\":"<<c.saved_overlapped<<",\"saved_interval\":"<<c.saved_interval<<",\"sent_at\":"<<x.sent_at<<",\"interval\":"<<x.interval<<",\"received\":"<<x.received
       <<",\"transferred\":"<<io.transferred<<",\"reply\":\""<<hex(x.bytes.data(),1024)<<"\",\"dispatch\":[";
    const auto ids=S::dispatch_identity(c);for(std::size_t i=0;i<ids.size();++i){if(i)out<<',';out<<ids[i];}out<<"]}";
    const auto text=out.str();if(text.size()+1>capacity)return 2;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 3;}}
