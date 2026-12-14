#include "startup_local.hpp"
#include "../render_selection/original_data.hpp"
#include <algorithm>
#include <cstring>

namespace {
using namespace neptune;
struct Record {char name[40];std::uint32_t size;std::uint8_t data[32];};
static_assert(sizeof(Record)==76);
struct Registry {
    const Record* values;std::uint32_t count;
    static std::int32_t get(void* p,recovered::RegistryArea,const char* name,void* out,std::uint32_t* n){
        const auto& r=*static_cast<Registry*>(p);
        for(std::uint32_t i=0;i<r.count;++i)if(!std::strcmp(name,r.values[i].name)){
            const auto size=r.values[i].size;
            if(!out){*n=size;return 0;}
            if(*n<size){*n=size;return 234;}
            std::memcpy(out,r.values[i].data,size);*n=size;return 0;
        }
        return 2;
    }
    static std::int32_t erase(void*,recovered::RegistryArea,const char*){return 0;}
    recovered::StartupEnvironment api(){return {this,nullptr,get,nullptr,erase,nullptr,nullptr};}
};
settings::State unpack(const std::uint32_t* p){
    settings::State s{};s.language_id=p[0];s.fallback_font=static_cast<std::uint8_t>(p[1]);
    s.language={static_cast<std::int16_t>(p[2]),static_cast<std::uint16_t>(p[3]),static_cast<std::uint16_t>(p[4])};
    s.style={static_cast<std::int16_t>(p[5]),static_cast<std::uint16_t>(p[6]),static_cast<std::uint16_t>(p[7])};
    s.menu_key={static_cast<std::uint16_t>(p[8]),static_cast<std::uint16_t>(p[9])};
    s.exit_key={static_cast<std::uint16_t>(p[10]),static_cast<std::uint16_t>(p[11])};
    for(unsigned i=0;i<13;++i){s.language_map[i]=static_cast<std::int32_t>(p[16+i]);s.fallback_supported[i]=static_cast<std::uint8_t>((p[30]>>i)&1);}
    return s;
}
void pack(std::uint32_t* p,const settings::State& s,const startup_local::LanguageNames& names){
    p[0]=s.language_id;p[1]=s.fallback_font;p[2]=static_cast<std::uint16_t>(s.language.count);p[3]=s.language.current;p[4]=s.language.requested;
    p[5]=static_cast<std::uint16_t>(s.style.count);p[6]=s.style.current;p[7]=s.style.requested;
    p[8]=s.menu_key.current;p[9]=s.menu_key.requested;p[10]=s.exit_key.current;p[11]=s.exit_key.requested;
    p[29]=0;p[30]=0;
    for(unsigned i=0;i<13;++i){
        p[16+i]=static_cast<std::uint32_t>(s.language_map[i]);p[30]|=std::uint32_t(s.fallback_supported[i])<<i;
        if(std::u16string(names[i])!=render_selection::original_languages[i])p[29]|=1u<<i;
    }
}
}
extern "C" __declspec(dllexport) std::uint32_t startup_preferred(const char16_t* p){return neptune::startup_local::preferred_language(p);}
extern "C" __declspec(dllexport) void startup_choices(std::uint32_t mode,std::uint32_t* p,const Record* values,std::uint32_t count){
    auto s=unpack(p);auto names=neptune::render_selection::original_languages;Registry registry{values,count};
    if(mode==0)neptune::startup_local::initialize_choices(s,names,p[0]);
    else if(mode==1)neptune::startup_local::load_choices(s,registry.api());
    else if(mode==2)neptune::startup_local::apply_fallback_names(s,names);
    else if(mode==3)neptune::startup_local::select_fallback_language(s);
    pack(p,s,names);
}
extern "C" __declspec(dllexport) void startup_options(std::uint8_t* p,const Record* values,std::uint32_t count){
    neptune::render_options::State s{};std::memcpy(s.resolution.data(),p,22);std::uint8_t mode=p[36];
    Registry registry{values,count};neptune::startup_local::load_render_options(s,mode,registry.api());
    std::memcpy(p,s.resolution.data(),22);
    p[22]=s.custom_resolution;p[23]=s.topmost;p[24]=s.transparent;p[25]=s.draw_fps;p[26]=s.multi_processor;
    std::memcpy(p+28,&s.monitor,2);std::memcpy(p+30,&s.fps_limit,2);p[36]=mode;
}
