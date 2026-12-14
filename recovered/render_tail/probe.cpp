#include "render_tail.hpp"
#include "labels.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace T=neptune::render_tail;
namespace {
struct Reader {const char* p;std::size_t left;template<class V>V take(){if(left<sizeof(V))throw std::runtime_error("input");V v;std::memcpy(&v,p,sizeof(v));p+=sizeof(v);left-=sizeof(v);return v;}};
std::string hex(const char16_t* text){std::ostringstream out;out<<std::hex<<std::setfill('0');for(;*text;++text){out<<std::setw(2)<<unsigned(*text&255)<<std::setw(2)<<unsigned(*text>>8);}return out.str();}
std::string list(const std::vector<std::string>& events){std::ostringstream out;out<<'[';for(std::size_t i=0;i<events.size();++i){if(i)out<<',';out<<'"'<<events[i]<<'"';}out<<']';return out.str();}
int copy(const std::string& value,char* out,std::size_t n){if(value.size()+1>n)return 2;std::memcpy(out,value.c_str(),value.size()+1);return 0;}
struct Tick {std::int64_t time;std::uint8_t active;};
struct Pacing {
 T::State state;RECT rectangle;bool iconic;std::int32_t status;std::vector<Tick> ticks;std::size_t next=0;std::vector<std::string> events;
 static Pacing& self(void* p){return *static_cast<Pacing*>(p);}
 static void rect(void* p,RECT& r){auto& s=self(p);s.events.push_back("rect");r=s.rectangle;}
 static bool minimized(void* p){auto& s=self(p);s.events.push_back("iconic");return s.iconic;}
 static std::int32_t present(void* p,std::uint32_t sync,std::uint32_t flags){auto& s=self(p);s.events.push_back("present:"+std::to_string(sync)+":"+std::to_string(flags));return s.status;}
 static void idle(void* p,bool active){self(p).events.push_back(active?"pause":"yield");}
 static std::int64_t clock(void* p){auto& s=self(p);if(s.next>=s.ticks.size())throw std::runtime_error("tick exhaustion");const auto t=s.ticks[s.next++];s.events.push_back("ticks:"+std::to_string(t.time));s.state.active.store(t.active);return t.time;}
};
struct Message {std::uint32_t wait,message;std::uint64_t wparam;std::int64_t lparam;};
struct Recovery {
 std::int32_t status,reason;bool device,warp,returned_device;std::uint16_t language;std::uint32_t fail_count,create_count=0,wait_count=0;std::vector<Message> messages;std::size_t next=0;std::vector<std::string> events;
 static Recovery* current;
 static Recovery& self(void* p){return *static_cast<Recovery*>(p);}
 static std::int32_t removed(void* p){auto& s=self(p);if(!s.device)return 0;s.events.push_back("reason:"+std::to_string(static_cast<std::uint32_t>(s.reason)));return s.reason;}
 static ULONG STDMETHODCALLTYPE release(void*){current->events.push_back("release");return 0;}
 static HRESULT WINAPI create(IDXGIAdapter* a,D3D_DRIVER_TYPE t,HMODULE m,UINT flags,const D3D_FEATURE_LEVEL* l,UINT count,UINT sdk,ID3D11Device** d,D3D_FEATURE_LEVEL* selected,ID3D11DeviceContext** c){
  if(a||t!=D3D_DRIVER_TYPE_HARDWARE||m||flags||l||count||sdk!=7||selected||c)throw std::runtime_error("create signature");
  auto& s=*current;const std::uint32_t status=s.create_count++<s.fail_count?0x887a0005u:0;
  static void* vtable[3]={nullptr,nullptr,reinterpret_cast<void*>(release)};static void** object=vtable;
  *d=s.returned_device?reinterpret_cast<ID3D11Device*>(&object):nullptr;
  s.events.push_back("create:"+std::to_string(status)+":"+std::to_string(s.returned_device));return static_cast<HRESULT>(status);
 }
 static bool available(void* p){auto& s=self(p);return T::available(s.warp,create);}
 static void wait(void* p,std::uint32_t ms,std::uint32_t mask,std::uint32_t flags){auto& s=self(p);++s.wait_count;s.events.push_back("wait:"+std::to_string(ms)+":"+std::to_string(mask)+":"+std::to_string(flags));}
 static bool peek(void* p,MSG& out){auto& s=self(p);if(s.next>=s.messages.size()||s.messages[s.next].wait!=s.wait_count){s.events.push_back("peek:none");return false;}const auto& m=s.messages[s.next++];out={};out.message=m.message;out.wParam=m.wparam;out.lParam=m.lparam;s.events.push_back("peek:"+std::to_string(m.message)+":"+std::to_string(m.wparam));return true;}
 static void translate(void* p,const MSG& m){self(p).events.push_back("translate:"+std::to_string(m.message));}
 static void dispatch(void* p,const MSG& m){self(p).events.push_back("dispatch:"+std::to_string(m.message));}
 static void quit(void* p,std::int32_t v){self(p).events.push_back("quit:"+std::to_string(v));}
 static void notify(void* p,std::int32_t status,std::int32_t reason){auto& s=self(p);s.events.push_back("notice:"+hex(T::device_lost_labels[s.language])+":"+std::to_string(static_cast<std::uint32_t>(status))+":"+std::to_string(static_cast<std::uint32_t>(reason)));}
};
Recovery* Recovery::current=nullptr;
}
extern "C" __declspec(dllexport) int pacing_probe(const void* input,std::size_t n,char* out,std::size_t capacity){try{
 Reader r{static_cast<const char*>(input),n};Pacing p;p.state.fps_limit=r.take<std::int16_t>();p.state.maximum_frequency=r.take<std::uint16_t>();p.state.timing_enabled=r.take<std::uint8_t>();p.state.fast_flag=r.take<std::uint8_t>();p.state.active=r.take<std::uint8_t>();p.iconic=r.take<std::uint8_t>()!=0;p.state.completed=r.take<std::int64_t>();p.state.last_paced=r.take<std::int64_t>();p.rectangle.left=r.take<std::int32_t>();p.rectangle.top=r.take<std::int32_t>();p.rectangle.right=r.take<std::int32_t>();p.rectangle.bottom=r.take<std::int32_t>();p.status=r.take<std::int32_t>();const auto count=r.take<std::uint32_t>();for(std::uint32_t i=0;i<count;++i)p.ticks.push_back({r.take<std::int64_t>(),r.take<std::uint8_t>()});if(r.left)return 1;
 const auto result=T::present_and_pace(p.state,{&p,Pacing::rect,Pacing::minimized,Pacing::present,Pacing::idle,Pacing::clock});
 std::ostringstream value;value<<"{\"presented\":"<<result.presented<<",\"lost\":"<<result.device_lost<<",\"status\":"<<static_cast<std::uint32_t>(result.status)<<",\"last\":"<<p.state.last_paced<<",\"active\":"<<unsigned(p.state.active.load())<<",\"events\":"<<list(p.events)<<'}';return copy(value.str(),out,capacity);
}catch(...){return 3;}}
extern "C" __declspec(dllexport) int recovery_probe(const void* input,std::size_t n,char* out,std::size_t capacity){try{
 Reader r{static_cast<const char*>(input),n};Recovery s;s.status=r.take<std::int32_t>();s.reason=r.take<std::int32_t>();s.device=r.take<std::uint8_t>();s.warp=r.take<std::uint8_t>();s.returned_device=r.take<std::uint8_t>();s.language=r.take<std::uint8_t>();s.fail_count=r.take<std::uint32_t>();const auto count=r.take<std::uint32_t>();for(std::uint32_t i=0;i<count;++i)s.messages.push_back({r.take<std::uint32_t>(),r.take<std::uint32_t>(),r.take<std::uint64_t>(),r.take<std::int64_t>()});if(r.left||s.language>=13)return 1;
 Recovery::current=&s;T::recover(s.status,{&s,Recovery::removed,Recovery::available,Recovery::wait,Recovery::peek,Recovery::translate,Recovery::dispatch,Recovery::quit,Recovery::notify});
 return copy("{\"events\":"+list(s.events)+'}',out,capacity);
}catch(...){return 3;}}
