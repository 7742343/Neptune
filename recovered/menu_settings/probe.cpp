#include "menu_settings.hpp"
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace S=neptune::settings;namespace O=neptune::object_names;namespace D=neptune::display;
namespace {
std::string hex(const void* data,std::size_t n){std::ostringstream out;out<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)out<<std::setw(2)<<unsigned(static_cast<const std::uint8_t*>(data)[i]);return out.str();}
std::string wide(const char16_t* p){return hex(p,std::char_traits<char16_t>::length(p)*2);}
struct Reader {const std::uint8_t* p;std::size_t n;void get(void* out,std::size_t size){if(size>n)throw std::runtime_error("short input");std::memcpy(out,p,size);p+=size;n-=size;}std::uint32_t u32(){std::uint32_t v;get(&v,4);return v;}};
struct Effects {
    std::vector<std::string> events;
    std::vector<void*> allocations;
    D::Producer* producer=nullptr;
    S::State* state=nullptr;
    static Effects* active;
    ~Effects(){for(auto* p:allocations)std::free(p);}
    static void* allocate(void* user,std::size_t size){auto& e=*static_cast<Effects*>(user);auto* p=std::malloc(size);if(!p)throw std::bad_alloc();std::memset(p,0xa5,size);e.allocations.push_back(p);e.events.push_back("allocate:"+std::to_string(size));return p;}
    static void release(void*,void*){throw std::runtime_error("Unexpected free in original reset");}
    static void fail(void*,const char* why){throw std::runtime_error(why);}
    static bool registry(void* user,const char* name,const void* data,std::uint32_t size){static_cast<Effects*>(user)->events.push_back(std::string("registry:")+name+":"+hex(data,size));return true;}
    static void toast(void* user,const char16_t* format,const std::uint64_t* args){static_cast<Effects*>(user)->events.push_back("toast:"+wide(format)+":"+wide(reinterpret_cast<const char16_t*>(args[0])));}
    static void popup(void* user,std::uint32_t mode,const char16_t* format,const std::uint64_t* args){static_cast<Effects*>(user)->events.push_back("popup:"+std::to_string(mode)+":"+wide(format)+":"+(args?wide(reinterpret_cast<const char16_t*>(args[0])):""));}
    static DWORD WINAPI wait(HANDLE handle,DWORD ms){auto& e=*active;e.events.push_back("wait:"+std::to_string(reinterpret_cast<std::uintptr_t>(handle))+":"+std::to_string(ms)+":"+std::to_string(e.producer->enabled.load())+":"+std::to_string(e.state->producer_mode));return WAIT_OBJECT_0;}
    static BOOL WINAPI close(HANDLE handle){auto& e=*active;e.events.push_back("close:"+std::to_string(reinterpret_cast<std::uintptr_t>(handle))+":"+std::to_string(e.producer->enabled.load())+":"+std::to_string(e.state->producer_mode));return TRUE;}
    neptune::font::RasterMemory memory(){return {this,allocate,release,fail};}
};
Effects* Effects::active=nullptr;
std::uintptr_t label(const char16_t* p){const auto n=reinterpret_cast<std::uintptr_t>(p);if(n==0x111 || n==0x222)return n;if(std::u16string(p)!=u"NullObject")throw std::runtime_error("Unknown label");return 0x555;}
void cache_json(std::ostringstream& out,const O::Cache& c){out<<'['<<(c.buckets?1:0)<<','<<unsigned(c.sentinel.kind)<<','<<label(c.sentinel.name)<<','<<label(c.sentinel.secondary_name)<<','<<(c.first==&c.sentinel?0x555:reinterpret_cast<std::uintptr_t>(c.first))<<','<<(c.last==&c.sentinel?0x555:reinterpret_cast<std::uintptr_t>(c.last))<<']';}
int output_text(const std::string& value,char* out,std::size_t capacity){if(value.size()+1>capacity)return 3;std::memcpy(out,value.c_str(),value.size()+1);return 0;}
}
extern "C" __declspec(dllexport) int settings_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
    Reader r{static_cast<const std::uint8_t*>(input),size};if(r.u32()!=0x534e5054)return 1;S::State state{};state.language_id=r.u32();if(state.language_id>=13)return 2;
    r.get(&state.language.current,4);r.get(&state.style.current,4);r.get(&state.menu_key,4);r.get(&state.exit_key,4);
    r.get(&state.fallback_font,1);r.get(&state.popup_notifications,1);r.get(&state.force_rebuild,1);r.get(&state.producer_mode,1);r.get(&state.mode,1);
    D::Producer producer{};r.get(&producer.has_extra,1);std::uint8_t changed[2];r.get(changed,2);producer.enabled.store(r.u32());producer.thread=reinterpret_cast<HANDLE>(0x1234);producer.extra=reinterpret_cast<HANDLE>(0x5678);
    r.get(state.language_map.data(),52);r.get(state.fallback_supported.data(),13);std::uint8_t warm[2];r.get(warm,2);
    Effects effects;Effects::active=&effects;effects.producer=&producer;effects.state=&state;
    O::Cache caches[2]{};std::vector<O::Entry> buckets[2];
    for(unsigned i=0;i<2;++i){auto& c=caches[i];if(warm[i]){buckets[i].resize(1024);c.buckets=buckets[i].data();}c.sentinel.kind=7;c.sentinel.name=reinterpret_cast<const char16_t*>(0x111);c.sentinel.secondary_name=reinterpret_cast<const char16_t*>(0x222);c.first=reinterpret_cast<O::Entry*>(0x333);c.last=reinterpret_cast<O::Entry*>(0x444);}
    const S::Environment environment{&effects,Effects::registry,Effects::toast,Effects::popup,{Effects::wait,Effects::close}};
    const bool rebuild=S::update(state,{changed[0],changed[1]},producer,caches[0],caches[1],effects.memory(),environment);
    std::uint16_t selections[]{state.language.current,state.language.requested,state.style.current,state.style.requested,state.menu_key.current,state.menu_key.requested,state.exit_key.current,state.exit_key.requested};
    std::ostringstream out;out<<"{\"selections\":\""<<hex(selections,sizeof(selections))<<"\",\"force\":"<<unsigned(state.force_rebuild)<<",\"producer_mode\":"<<unsigned(state.producer_mode)<<",\"enabled\":"<<producer.enabled.load()<<",\"changed\":\""<<hex(changed,2)<<"\",\"rebuild\":"<<unsigned(rebuild)<<",\"caches\":[";cache_json(out,caches[0]);out<<',';cache_json(out,caches[1]);out<<"],\"events\":[";
    for(std::size_t i=0;i<effects.events.size();++i){if(i)out<<',';out<<'"'<<effects.events[i]<<'"';}out<<"]}";return output_text(out.str(),output,capacity);
}catch(...){return 4;}}

// Full-byte normalization of cache reset, including inactive collision chains.
extern "C" __declspec(dllexport) int cache_probe(const void* input,std::size_t size,void* output,std::size_t capacity){try{
    Reader r{static_cast<const std::uint8_t*>(input),size};const auto mode=r.u32(),warm=r.u32();if(mode<1 || mode>2)return 1;
    std::vector<O::Entry> nodes(1032);O::Cache c{};r.get(&c.sentinel,48);r.get(nodes.data(),nodes.size()*48);
    for(auto& node:nodes){const auto index=reinterpret_cast<std::uintptr_t>(node.next);if(index>nodes.size())return 2;node.next=index?nodes.data()+index-1:nullptr;}
    if(warm)c.buckets=nodes.data();Effects effects;
    O::reset(c,mode==1?O::Variant::mode1:O::Variant::mode2,effects.memory());
    if(c.first!=&c.sentinel || c.last!=&c.sentinel)return 5;
    std::vector<O::Entry> normalized(1033);normalized[0]=c.sentinel;
    if(reinterpret_cast<std::uintptr_t>(normalized[0].name)>0x100000)normalized[0].name=reinterpret_cast<const char16_t*>(0x555);
    if(reinterpret_cast<std::uintptr_t>(normalized[0].secondary_name)>0x100000)normalized[0].secondary_name=reinterpret_cast<const char16_t*>(0x555);
    std::memcpy(normalized.data()+1,c.buckets,0xc000);std::memcpy(normalized.data()+1025,nodes.data()+1024,8*48);
    for(std::size_t i=1;i<normalized.size();++i){auto& node=normalized[i];node.next=node.next?reinterpret_cast<O::Entry*>(node.next-nodes.data()+1):nullptr;}
    if(capacity<normalized.size()*48)return 3;std::memcpy(output,normalized.data(),normalized.size()*48);return 0;
}catch(...){return 4;}}
