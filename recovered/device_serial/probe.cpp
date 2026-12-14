#include "device_serial.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace D=neptune::devices;
namespace {
std::string hex(const void* p,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const unsigned char*>(p)[i]);return s.str();}
struct Reader{const unsigned char* p;std::size_t n;void read(void* dst,std::size_t size){if(size>n)throw std::runtime_error("short input");std::memcpy(dst,p,size);p+=size;n-=size;}template<class T>T get(){T v;read(&v,sizeof(v));return v;}};
struct Completion {std::int32_t result;std::uint32_t count,error;};
struct Effects {
    D::Transport* t;D::Exchange* s;D::SerialState* io;unsigned mode;std::uint64_t open_handle,event_handle;std::int32_t results[6],accept,reject;std::uint32_t write_count,write_error,last_error=0;unsigned char dcb[28];std::vector<std::int64_t> times;std::vector<Completion> reads,completions;std::size_t ti=0,ri=0,oi=0;std::vector<std::string> events;static Effects* active;
    void ov(OVERLAPPED* p){if(p!=&t->overlapped)throw std::runtime_error("overlapped pointer");}
    std::string snapshot(){return std::to_string(s->awaiting_reply)+":"+std::to_string(t->pending)+":"+std::to_string(s->received)+":"+std::to_string(io->transferred);}
    static HANDLE WINAPI open(LPCSTR path,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES security,DWORD disposition,DWORD flags,HANDLE template_file){auto& e=*active;if(std::strcmp(path,"\\\\.\\COM7")||access!=0xc0000000||share||security||disposition!=3||template_file)throw std::runtime_error("CreateFile contract");e.events.push_back("open:"+std::to_string(flags)+":"+hex(&e.t->overlapped,32)+":"+e.snapshot());return reinterpret_cast<HANDLE>(e.open_handle);}
    static HANDLE WINAPI event(LPSECURITY_ATTRIBUTES security,BOOL manual,BOOL initial,LPCSTR name){auto& e=*active;if(security||manual||initial||name)throw std::runtime_error("event contract");e.events.push_back("event");return reinterpret_cast<HANDLE>(e.event_handle);}
    static BOOL WINAPI setup(HANDLE h,DWORD in,DWORD out){auto& e=*active;if(h!=e.t->serial||in!=1024||out!=1024)throw std::runtime_error("SetupComm");e.events.push_back("setup");return e.results[0];}
    static BOOL WINAPI timeouts(HANDLE h,LPCOMMTIMEOUTS p){auto& e=*active;if(h!=e.t->serial)throw std::runtime_error("timeout handle");e.events.push_back("timeouts:"+hex(p,20));return e.results[1];}
    static BOOL WINAPI get(HANDLE h,LPDCB p){auto& e=*active;if(h!=e.t->serial)throw std::runtime_error("DCB handle");e.events.push_back("get:"+hex(p,28));std::memcpy(p,e.dcb,28);return e.results[2];}
    static BOOL WINAPI set(HANDLE h,LPDCB p){auto& e=*active;if(h!=e.t->serial)throw std::runtime_error("DCB handle");e.events.push_back("set:"+hex(p,28));return e.results[3];}
    static BOOL WINAPI purge(HANDLE h,DWORD flags){auto& e=*active;if(h!=e.t->serial||flags!=15)throw std::runtime_error("PurgeComm");e.events.push_back("purge:15");return e.results[4];}
    static BOOL WINAPI write(HANDLE h,LPCVOID bytes,DWORD length,LPDWORD count,LPOVERLAPPED ov){auto& e=*active;e.ov(ov);if(h!=e.t->serial||length!=17)throw std::runtime_error("WriteFile");e.events.push_back("write:"+hex(bytes,length)+":"+e.snapshot());*count=e.write_count;e.last_error=e.write_error;return e.results[5];}
    static BOOL WINAPI read(HANDLE h,LPVOID bytes,DWORD length,LPDWORD count,LPOVERLAPPED ov){auto& e=*active;e.ov(ov);if(h!=e.t->serial||bytes!=e.s->bytes.data()+e.s->received||length!=1023u-static_cast<unsigned>(e.s->received)||count!=&e.io->transferred||e.ri==e.reads.size())throw std::runtime_error("ReadFile");const auto r=e.reads[e.ri++];if(r.count>length)throw std::runtime_error("read overflow");e.events.push_back("read:"+std::to_string(length)+":"+e.snapshot());for(unsigned i=0;i<r.count;++i)static_cast<unsigned char*>(bytes)[i]=static_cast<unsigned char>(0x39+i*11);*count=r.count;e.last_error=r.error;return r.result;}
    static DWORD WINAPI error(){auto& e=*active;e.events.push_back("error:"+std::to_string(e.last_error));return e.last_error;}
    static BOOL WINAPI result(HANDLE h,LPOVERLAPPED ov,LPDWORD count,BOOL wait){auto& e=*active;e.ov(ov);if(h!=e.t->serial||e.oi==e.completions.size())throw std::runtime_error("GetOverlappedResult");const auto r=e.completions[e.oi++];const bool read=count==&e.io->transferred;e.events.push_back("result:"+std::to_string(wait)+":"+(read?"read":"local")+":"+e.snapshot());if(read){if(r.count>1023u-static_cast<unsigned>(e.s->received))throw std::runtime_error("completion overflow");for(unsigned i=0;i<r.count;++i)e.s->bytes[e.s->received+i]=static_cast<unsigned char>(0x39+i*11);}*count=r.count;e.last_error=r.error;return r.result;}
    static BOOL WINAPI cancel(HANDLE h,LPOVERLAPPED ov){auto& e=*active;e.ov(ov);if(h!=e.t->serial)throw std::runtime_error("cancel handle");e.events.push_back("cancel:"+e.snapshot());return FALSE;}
    static BOOL WINAPI close(HANDLE h){auto& e=*active;e.events.push_back("close:"+std::to_string(reinterpret_cast<std::uintptr_t>(h))+":"+e.snapshot());return FALSE;}
    static BOOL WINAPI counter(LARGE_INTEGER* n){auto& e=*active;if(e.ti==e.times.size())throw std::runtime_error("time exhausted");n->QuadPart=e.times[e.ti++];e.events.push_back("counter:"+std::to_string(n->QuadPart));return TRUE;}
    static std::int32_t parse(void* user,const std::uint8_t* p,std::int32_t n){auto& e=*static_cast<Effects*>(user);e.events.push_back("parse:"+std::to_string(n)+":"+hex(p,n)+":"+e.snapshot());if(e.reject>0&&n>=e.reject)return -1;return e.accept>0&&n>=e.accept?1:0;}
};
Effects* Effects::active=nullptr;
}
extern "C" __declspec(dllexport) int serial_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
    Reader in{static_cast<const unsigned char*>(input),size};if(in.get<std::uint32_t>()!=0x5352504e)return 1;const auto mode=in.get<std::uint32_t>();const auto wait=in.get<std::uint8_t>();D::Transport t;D::Exchange s;D::SerialState io;D::Counter clock;Effects e{};e.t=&t;e.s=&s;e.io=&io;e.mode=mode;Effects::active=&e;
    t.pending=in.get<std::uint8_t>();s.awaiting_reply=in.get<std::uint8_t>();t.serial=reinterpret_cast<HANDLE>(in.get<std::uint64_t>());in.read(&t.overlapped,32);in.read(s.bytes.data(),1024);s.received=in.get<std::int32_t>();s.sent_at=in.get<std::int64_t>();s.interval=in.get<std::int64_t>();io.transferred=in.get<std::uint32_t>();
    const auto baud=in.get<std::uint32_t>();const auto overlapped=in.get<std::int32_t>();e.open_handle=in.get<std::uint64_t>();e.event_handle=in.get<std::uint64_t>();in.read(e.results,24);e.write_count=in.get<std::uint32_t>();e.write_error=in.get<std::uint32_t>();in.read(e.dcb,28);e.accept=in.get<std::int32_t>();e.reject=in.get<std::int32_t>();clock.ticks_per_ms=in.get<std::int64_t>();clock.query=Effects::counter;
    auto n=in.get<std::uint32_t>();if(n>32)return 2;while(n--)e.times.push_back(in.get<std::int64_t>());
    for(auto* v:{&e.reads,&e.completions}){n=in.get<std::uint32_t>();if(n>32)return 2;while(n--)v->push_back({in.get<std::int32_t>(),in.get<std::uint32_t>(),in.get<std::uint32_t>()});}if(in.n)return 2;
    D::SerialApi api{Effects::open,Effects::event,Effects::setup,Effects::timeouts,Effects::get,Effects::set,Effects::purge,Effects::write,Effects::read,Effects::error,Effects::result,Effects::cancel,Effects::close};int result=0;
    if(mode==0)result=D::open_serial(t,s,"\\\\.\\COM7",baud,overlapped,api);
    else if(mode==1){unsigned char data[17];for(unsigned i=0;i<17;++i)data[i]=i;result=D::send_serial(t,s,clock,data,17,api);}
    else if(mode==2)result=D::poll_serial(t,s,io,clock,wait,Effects::parse,&e,api);
    else if(mode==3)D::close_serial(t,api);else return 2;
    std::ostringstream out;out<<"{\"return\":"<<result<<",\"serial\":"<<reinterpret_cast<std::uintptr_t>(t.serial)<<",\"pending\":"<<unsigned(t.pending)<<",\"awaiting\":"<<unsigned(s.awaiting_reply)<<",\"received\":"<<s.received<<",\"sent_at\":"<<s.sent_at<<",\"interval\":"<<s.interval<<",\"transferred\":"<<io.transferred<<",\"overlapped\":\""<<hex(&t.overlapped,32)<<"\",\"bytes\":\""<<hex(s.bytes.data(),1024)<<"\",\"events\":[";
    for(std::size_t i=0;i<e.events.size();++i){if(i)out<<',';out<<'"'<<e.events[i]<<'"';}out<<"]}";const auto text=out.str();if(text.size()+1>capacity)return 3;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(const std::exception& ex){if(capacity){std::strncpy(output,ex.what(),capacity-1);output[capacity-1]=0;}return 4;}}
