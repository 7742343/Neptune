#include "device_movement.hpp"
#include "device_labels.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace D=neptune::devices;
namespace {
std::string hex(const void* p,std::size_t n){std::ostringstream o;o<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)o<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return o.str();}
std::string wide(const char16_t* p){return hex(p,std::char_traits<char16_t>::length(p)*2);}
struct Reader {const unsigned char* p;std::size_t n;template<class T>T get(){if(n<sizeof(T))throw std::runtime_error("short input");T v;std::memcpy(&v,p,sizeof(T));p+=sizeof(T);n-=sizeof(T);return v;}};
struct Effects {
    D::Runtime* runtime;
    std::vector<std::string> events;
    std::int32_t check_default,check_fail_at,check_failure,move_default,move_fail_at,move_failure;
    std::uint32_t checks=0,moves=0,reconnects=0,ticks=0;
    std::uint64_t race_bits=0,thread_handle=0;
    std::uint8_t replacement=0;
    std::vector<std::int32_t> reconnect_values;
    std::vector<std::uint64_t> counter_values;
    static Effects* active;
    std::string snapshot(){auto& r=*runtime;return std::to_string(r.status.value)+":"+std::to_string(r.testing_lock.load())+":"+std::to_string(r.reconnecting.load())+":"+std::to_string(r.status.testing)+":"+std::to_string(r.status.connected)+":"+std::to_string(D::is_reset_dispatch(r.driver));}
    static std::int32_t check(void* p,std::uint8_t wait){auto& e=*static_cast<Effects*>(p);auto result=e.checks++==static_cast<unsigned>(e.check_fail_at)?e.check_failure:e.check_default;e.events.push_back("check:"+std::to_string(wait)+":"+std::to_string(result));return result;}
    static std::int32_t move(void* p,std::uint16_t x,std::uint16_t y){auto& e=*static_cast<Effects*>(p);auto result=e.moves++==static_cast<unsigned>(e.move_fail_at)?e.move_failure:e.move_default;e.events.push_back("move:"+std::to_string(x)+":"+std::to_string(y)+":"+std::to_string(result));return result;}
    static std::int32_t replacement_move(void* p,std::uint16_t x,std::uint16_t y){auto& e=*static_cast<Effects*>(p);e.events.push_back("replacement:"+std::to_string(x)+":"+std::to_string(y));return 7;}
    static std::int32_t c8(void* p,std::uint8_t v){auto& e=*static_cast<Effects*>(p);e.events.push_back("c8:"+std::to_string(v));return move(p,v,0);}
    static std::int32_t d0(void* p,std::uint8_t v){auto& e=*static_cast<Effects*>(p);e.events.push_back("d0:"+std::to_string(v));return move(p,v,0);}
    static std::int32_t e0(void* p,std::uint16_t v){auto& e=*static_cast<Effects*>(p);e.events.push_back("e0:"+std::to_string(v));return move(p,v,0);}
    static std::int32_t reconnect(void* p){auto& e=*static_cast<Effects*>(p);if(e.reconnects>=e.reconnect_values.size())throw std::runtime_error("unexpected reconnect");auto result=e.reconnect_values[e.reconnects++];e.events.push_back("reconnect:"+std::to_string(result));if(result>=0 && e.replacement)e.runtime->driver.move=replacement_move;return result;}
    static void toast(void* p,const char16_t* text,const std::uint64_t* args,std::uint32_t count){auto& e=*static_cast<Effects*>(p);std::string event="toast:"+wide(text);for(std::uint32_t i=0;i<count;++i)event+=":"+std::to_string(args[i]);e.events.push_back(event);if(text==D::labels::reconnect_failed[e.runtime->language])e.runtime->reconnecting.fetch_or(e.race_bits);}
    static std::uintptr_t launch(void* p,D::ThreadKind kind,D::Reconnect callback,void* user){auto& e=*static_cast<Effects*>(p);if(kind==D::ThreadKind::reconnect && (callback!=reconnect || user!=p))throw std::runtime_error("lost original reconnect callback");e.events.push_back(std::string("launch:")+(kind==D::ThreadKind::reconnect?"reconnect:":"movement:")+e.snapshot());return e.thread_handle;}
    static BOOL WINAPI counter(LARGE_INTEGER* output){auto& e=*active;if(e.ticks>=e.counter_values.size())throw std::runtime_error("unexpected counter");const auto v=e.counter_values[e.ticks++];std::memcpy(&output->QuadPart,&v,8);e.events.push_back("counter:"+std::to_string(v));return TRUE;}
    static void WINAPI sleep(DWORD ms){auto& e=*active;e.events.push_back("sleep:"+std::to_string(ms)+":"+e.snapshot());}
    static BOOL WINAPI close(HANDLE handle){auto& e=*active;e.events.push_back("close:"+std::to_string(reinterpret_cast<std::uintptr_t>(handle))+":"+std::to_string(e.runtime->transport.pending)+":"+e.snapshot());return FALSE;}
    static int WSAAPI socket(SOCKET value){auto& e=*active;e.events.push_back("socket:"+std::to_string(value)+":"+e.snapshot());return SOCKET_ERROR;}
    static BOOL WINAPI cancel(HANDLE handle,LPOVERLAPPED overlapped){auto& e=*active;if(overlapped!=&e.runtime->transport.overlapped)throw std::runtime_error("wrong overlapped");e.events.push_back("cancel:"+std::to_string(reinterpret_cast<std::uintptr_t>(handle))+":"+std::to_string(e.runtime->transport.pending));return FALSE;}
    static BOOL WINAPI result(HANDLE handle,LPOVERLAPPED overlapped,LPDWORD count,BOOL wait){auto& e=*active;if(overlapped!=&e.runtime->transport.overlapped)throw std::runtime_error("wrong overlapped");e.events.push_back("overlapped:"+std::to_string(reinterpret_cast<std::uintptr_t>(handle))+":"+std::to_string(*count)+":"+std::to_string(wait));*count=123;return FALSE;}
};
Effects* Effects::active=nullptr;
std::intptr_t offset(const D::Status& s,const char16_t* p){return reinterpret_cast<std::intptr_t>(p)-reinterpret_cast<std::intptr_t>(s.buffers);}
}
extern "C" __declspec(dllexport) int device_probe(const void* input,std::size_t bytes,char* output,std::size_t capacity){try{
    Reader reader{static_cast<const unsigned char*>(input),bytes};if(reader.get<std::uint32_t>()!=0x44504e54)return 1;
    const auto mode=reader.get<std::uint32_t>();D::Runtime r{};
    r.status.value=reader.get<std::uint16_t>();r.status.connected=reader.get<std::uint8_t>();r.status.testing=reader.get<std::uint8_t>();r.status.buffer_index=reader.get<std::uint32_t>();
    r.testing_lock.store(reader.get<std::uint64_t>());r.reconnecting.store(reader.get<std::uint64_t>());r.language=reader.get<std::uint32_t>();r.ticks_per_ms=reader.get<std::int64_t>();
    r.transport.socket=reader.get<std::uint64_t>();r.transport.serial=reinterpret_cast<HANDLE>(reader.get<std::uint64_t>());r.transport.overlapped.hEvent=reinterpret_cast<HANDLE>(reader.get<std::uint64_t>());r.transport.pending=reader.get<std::uint8_t>();
    Effects e{};e.runtime=&r;Effects::active=&e;
    e.check_default=reader.get<std::int32_t>();e.check_fail_at=reader.get<std::int32_t>();e.check_failure=reader.get<std::int32_t>();e.move_default=reader.get<std::int32_t>();e.move_fail_at=reader.get<std::int32_t>();e.move_failure=reader.get<std::int32_t>();
    const auto x=reader.get<std::uint16_t>(),y=reader.get<std::uint16_t>();const auto reset=reader.get<std::uint8_t>();
    e.race_bits=reader.get<std::uint64_t>();e.replacement=reader.get<std::uint8_t>();e.thread_handle=reader.get<std::uint64_t>();
    for(auto count=reader.get<std::uint32_t>();count;--count)e.reconnect_values.push_back(reader.get<std::int32_t>());
    for(auto count=reader.get<std::uint32_t>();count;--count)e.counter_values.push_back(reader.get<std::uint64_t>());
    std::memset(r.status.buffers,0xa5,sizeof(r.status.buffers));
    for(unsigned language=0;language<13;++language)r.status.displayed[language].store(r.status.buffers[language][r.status.buffer_index]);
    r.driver={&e,Effects::check,Effects::move,Effects::c8,Effects::d0,Effects::d0,Effects::e0,Effects::reconnect};if(reset)D::reset_dispatch(r.driver);
    const D::Environment env{&e,Effects::toast,Effects::launch,Effects::counter,Effects::sleep,Effects::close,Effects::socket,Effects::cancel,Effects::result};
    std::int32_t result=0;std::intptr_t previous=-1;std::string trajectory;
    switch(mode){
    case 0:for(auto count=reader.get<std::uint32_t>();count;--count){const auto value=reader.get<std::uint16_t>();const auto rate=reader.get<std::int32_t>();previous=offset(r.status,D::publish_status(r.status,value,rate));}break;
    case 1:{const auto path=D::movement_path();result=path.count;trajectory=hex(path.steps.data(),path.count*2);break;}
    case 2:D::request_movement_test(r,env);break;
    case 3:result=D::movement_worker(r,env);break;
    case 4:result=D::move(r,env,x,y);break;
    case 5:result=D::reconnect_now(r,env);break;
    case 6:result=D::reconnect_worker(r,env,Effects::reconnect,&e);break;
    case 7:D::disconnect(r,env);break;
    case 8:result=D::check(r,env,static_cast<std::uint8_t>(x));break;
    case 9:result=D::operation_c8(r,env,static_cast<std::uint8_t>(x));break;
    case 10:result=D::operation_d0(r,env,static_cast<std::uint8_t>(x));break;
    case 11:result=D::operation_e0(r,env,x);break;
    default:return 2;}
    if(reader.n || r.language>=13)return 3;
    std::ostringstream o;o<<"{\"result\":"<<result<<",\"value\":"<<r.status.value<<",\"connected\":"<<unsigned(r.status.connected)<<",\"testing\":"<<unsigned(r.status.testing)<<",\"buffer_index\":"<<r.status.buffer_index<<",\"testing_lock\":"<<r.testing_lock.load()<<",\"reconnecting\":"<<r.reconnecting.load()<<",\"socket\":"<<r.transport.socket<<",\"serial\":"<<reinterpret_cast<std::uintptr_t>(r.transport.serial)<<",\"event\":"<<reinterpret_cast<std::uintptr_t>(r.transport.overlapped.hEvent)<<",\"pending\":"<<unsigned(r.transport.pending)<<",\"dispatch_reset\":"<<unsigned(D::is_reset_dispatch(r.driver))<<",\"previous\":"<<previous<<",\"path\":\""<<trajectory<<"\",\"buffers\":\""<<hex(r.status.buffers,sizeof(r.status.buffers))<<"\",\"displayed\":[";
    for(unsigned i=0;i<13;++i){if(i)o<<',';o<<offset(r.status,r.status.displayed[i].load());}o<<"],\"events\":[";
    for(std::size_t i=0;i<e.events.size();++i){if(i)o<<',';o<<'"'<<e.events[i]<<'"';}o<<"]}";const auto text=o.str();if(text.size()+1>capacity)return 4;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(const std::exception& error){if(std::strlen(error.what())+1<=capacity)std::strcpy(output,error.what());return 5;}}
