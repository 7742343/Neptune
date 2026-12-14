#include "preset_runtime.hpp"
#include "../config_defaults/config_labels.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace C=neptune::config;namespace I=neptune::ui::interaction;namespace P=neptune::preset;
namespace {
std::string hex(const void* data,std::size_t size){std::ostringstream out;out<<std::hex<<std::setfill('0');for(std::size_t i=0;i<size;++i)out<<std::setw(2)<<unsigned(static_cast<const std::uint8_t*>(data)[i]);return out.str();}
std::string wide(const char16_t* p){return hex(p,std::char_traits<char16_t>::length(p)*2);}
struct Reader {const std::uint8_t* data;std::size_t remaining;void get(void* dest,std::size_t n){if(n>remaining)throw std::runtime_error("Short input");std::memcpy(dest,data,n);data+=n;remaining-=n;}std::uint32_t u32(){std::uint32_t v;get(&v,4);return v;}};
struct Effects {std::int16_t async[256]{};std::vector<std::string> events;};
std::int16_t key(void* p,std::int32_t n){auto& e=*static_cast<Effects*>(p);e.events.push_back("key:"+std::to_string(n)+":"+std::to_string(std::uint16_t(e.async[n])));return e.async[n];}
bool write(void* p,const char* name,const void* value,std::uint32_t size){static_cast<Effects*>(p)->events.push_back(std::string("registry:")+name+":"+hex(value,size));return true;}
void notice(void* p,const char16_t* format,const std::uint64_t* args){static_cast<Effects*>(p)->events.push_back("notice:"+wide(format)+":"+wide(reinterpret_cast<const char16_t*>(args[0])));}
}
extern "C" __declspec(dllexport) int preset_probe(const void* input,std::size_t length,char* output,std::size_t capacity){try{
    Reader r{static_cast<const std::uint8_t*>(input),length};if(r.u32()!=0x52504e54)return 1;const auto language=r.u32();if(language>=13)return 2;
    C::Controller c{};Effects effects;P::Latches latches{};I::Keys keys{};std::int16_t local,remote;
    r.get(c.storage.values.data(),c.storage.values.size());r.get(&c.ar,sizeof(c.ar));r.get(c.ar_keys.data(),6);r.get(&c.ar_key_count,2);
    r.get(&c.items,sizeof(c.items));r.get(c.item_keys.data(),8);r.get(&c.item_key_count,2);
    r.get(&latches,9);r.get(&local,2);r.get(&remote,2);r.get(keys.samples,256);r.get(effects.async,512);keys.user=&effects;keys.async_state=key;
    C::Table* tables[]={&c.tables.ar[0],&c.tables.ar[1],&c.tables.ar[2],&c.tables.items[0],&c.tables.items[1],&c.tables.items[2],&c.tables.items[3]};
    for(auto* table:tables){r.get(table->slots.data(),2048);for(auto& p:table->bindings){std::uint16_t offset;r.get(&offset,2);p=c.storage.values.data()+offset;}}
    c.ar_labels=C::labels::ar[language];c.item_labels=C::labels::items[language];C::ControllerEnvironment env{};env.tables.context=&effects;env.tables.write_registry=write;
    P::update(c,latches,keys,local,remote,language,env,{&effects,notice});
    std::ostringstream out;out<<"{\"values\":\""<<hex(c.storage.values.data(),c.storage.values.size())<<"\",\"ar\":\""<<hex(&c.ar,sizeof(c.ar))<<"\",\"items\":\""<<hex(&c.items,sizeof(c.items))<<"\",\"latches\":\""<<hex(&latches,9)<<"\",\"keys\":\""<<hex(keys.samples,256)<<"\",\"events\":[";
    for(std::size_t i=0;i<effects.events.size();++i){if(i)out<<',';out<<'"'<<effects.events[i]<<'"';}out<<"]}";const auto result=out.str();if(result.size()+1>capacity)return 3;std::memcpy(output,result.c_str(),result.size()+1);return 0;
}catch(...){return 4;}}
