#include "runtime_hotkeys.hpp"
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace H=neptune::hotkeys;namespace S=neptune::settings;namespace I=neptune::ui::interaction;
namespace {
std::string hex(const void* data,std::size_t n){std::ostringstream s;s<<std::hex<<std::setfill('0');for(std::size_t i=0;i<n;++i)s<<std::setw(2)<<unsigned(static_cast<const std::uint8_t*>(data)[i]);return s.str();}
struct Reader{const std::uint8_t* data;std::size_t size;void get(void* p,std::size_t n){if(n>size)throw std::runtime_error("Short input");std::memcpy(p,data,n);data+=n;size-=n;}};
struct Effects{std::uint64_t tick;std::int16_t async[256];std::vector<std::string> events;};
std::int16_t key(void* user,std::int32_t k){auto& e=*static_cast<Effects*>(user);e.events.push_back("key:"+std::to_string(k)+":"+std::to_string(std::uint16_t(e.async[k])));return e.async[k];}
std::uint64_t clock(void* user){auto& e=*static_cast<Effects*>(user);e.events.push_back("tick:"+std::to_string(e.tick));return e.tick;}
}
extern "C" __declspec(dllexport) int hotkeys_probe(const void* input,std::size_t size,char* output,std::size_t capacity){try{
    Reader r{static_cast<const std::uint8_t*>(input),size};std::uint32_t magic;r.get(&magic,4);if(magic!=0x48504e54)return 1;
    H::State state{};S::State settings{};Effects effects{};I::Keys keys{};std::uint64_t now;
    r.get(&state.menu_rebinding,6);r.get(&settings.popup_notifications,1);r.get(&settings.menu_key,4);r.get(&settings.exit_key,4);
    r.get(&now,8);r.get(&effects.tick,8);r.get(&state.exit_released_at,8);r.get(&state.menu_hold_started,8);r.get(&state.exit_hold_started,8);r.get(&state.escape_hold_started,8);
    r.get(keys.samples,256);r.get(effects.async,512);keys.user=&effects;keys.async_state=key;
    H::update(settings,state,keys,now,{&effects,clock});
    const std::uint16_t choices[]{settings.menu_key.current,settings.menu_key.requested,settings.exit_key.current,settings.exit_key.requested};
    const std::uint64_t timers[]{state.exit_released_at,state.menu_hold_started,state.exit_hold_started,state.escape_hold_started};
    std::ostringstream out;out<<"{\"state\":\""<<hex(&state.menu_rebinding,6)<<"\",\"choices\":\""<<hex(choices,8)<<"\",\"timers\":\""<<hex(timers,32)<<"\",\"keys\":\""<<hex(keys.samples,256)<<"\",\"events\":[";
    for(std::size_t i=0;i<effects.events.size();++i){if(i)out<<',';out<<'"'<<effects.events[i]<<'"';}out<<"]}";
    const auto text=out.str();if(text.size()+1>capacity)return 2;std::memcpy(output,text.c_str(),text.size()+1);return 0;
}catch(...){return 3;}}
