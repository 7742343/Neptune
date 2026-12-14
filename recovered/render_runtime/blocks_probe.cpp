#include "render_runtime.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace R=neptune::render_runtime;namespace C=neptune::config;namespace I=neptune::ui::interaction;
namespace {
std::string hex(const void* data,std::size_t n){std::ostringstream out;out<<std::hex<<std::setfill('0');const auto* p=static_cast<const unsigned char*>(data);for(std::size_t i=0;i<n;++i)out<<std::setw(2)<<unsigned(p[i]);return out.str();}
struct Input {const unsigned char* p;std::size_t n;void take(void* out,std::size_t bytes){if(bytes>n)throw std::runtime_error("Short input");std::memcpy(out,p,bytes);p+=bytes;n-=bytes;}template<class T>T take(){T value;take(&value,sizeof(value));return value;}};
struct Effects {std::vector<std::string> events;std::int16_t keys[256]{};};
bool write(void* user,const char* name,const void* data,std::uint32_t size){static_cast<Effects*>(user)->events.emplace_back(std::string(name)+":"+hex(data,size));return false;}
std::int16_t key(void* user,std::int32_t code){auto& e=*static_cast<Effects*>(user);const auto value=e.keys[code];e.events.emplace_back("key:"+std::to_string(code)+":"+std::to_string(std::uint16_t(value)));return value;}
}
extern "C" __declspec(dllexport) int render_blocks_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
    Input in{static_cast<const unsigned char*>(input),size};const auto mode=in.take<std::uint32_t>();Effects effects;std::ostringstream out;
    if(mode==0){
        C::Storage c{};in.take(c.values.data(),c.values.size());
        auto target=in.take<std::uint8_t>(),available=in.take<std::uint8_t>(),first=in.take<std::uint8_t>(),second=in.take<std::uint8_t>();
        auto blocker=in.take<std::uint32_t>();neptune::render_options::State options{};options.super_optimization=in.take<std::uint32_t>();
        std::uint8_t unused=0;std::uint16_t previous=0;float center=0;
        R::Shared shared{target,available,unused,first,second,blocker,center,center,unused,unused,previous};
        R::apply_mode_constraints(c,shared,options);
        out<<"{\"configuration\":\""<<hex(c.values.data(),c.values.size())<<"\",\"flags\":\""<<hex(&first,1)<<hex(&second,1)<<"\",\"optimization\":"<<options.super_optimization;
    }else if(mode==1){
        C::Controller c{};std::uint16_t previous=0;
        in.take(&c.ar.cycle_key,2);in.take(&c.ar.previous_cycle_key,2);
        in.take(c.ar_keys.data(),6);in.take(c.previous_ar_keys.data(),6);
        in.take(&c.ar_key_count,2);in.take(&c.previous_ar_key_count,2);
        in.take(&c.items.cycle_key,2);in.take(&c.items.previous_cycle_key,2);
        in.take(c.item_keys.data(),8);in.take(c.previous_item_keys.data(),8);
        in.take(&c.item_key_count,2);in.take(&previous,2);
        C::ControllerEnvironment api{};api.tables.context=&effects;api.tables.write_registry=write;
        R::persist_preset_keys(c,previous,api);
        out<<"{\"previous\":\""<<hex(&c.ar.previous_cycle_key,2)<<hex(c.previous_ar_keys.data(),6)<<hex(&c.previous_ar_key_count,2)
            <<hex(&c.items.previous_cycle_key,2)<<hex(c.previous_item_keys.data(),8)<<hex(&previous,2)<<"\"";
    }else if(mode==2){
        I::Runtime runtime{};I::Keys keys{};in.take(&runtime.local_last_key,2);in.take(&runtime.remote_last_key,2);
        in.take(keys.samples,256);in.take(effects.keys,512);keys.user=&effects;keys.async_state=key;
        R::release_captured_keys(runtime,keys);
        out<<"{\"captured\":\""<<hex(&runtime.local_last_key,2)<<hex(&runtime.remote_last_key,2)<<"\",\"keys\":\""<<hex(keys.samples,256)<<"\"";
    }else return 1;
    if(in.n)return 2;
    out<<",\"events\":[";for(std::size_t i=0;i<effects.events.size();++i){if(i)out<<',';out<<'"'<<effects.events[i]<<'"';}out<<"]}";
    const auto text=out.str();if(text.size()+1>capacity)return 3;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 4;}}
