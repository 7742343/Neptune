#include "startup_local.hpp"
#include "../render_selection/original_data.hpp"
#include "../startup_flow/startup_flow.hpp"
#include <cstring>

namespace neptune::startup_local {
namespace {
constexpr const char16_t* codes[]={u"zh",u"en",u"vi",u"ko",u"ru",u"pt",u"th",u"tr",u"es",u"de",u"fr",u"ms",u"ja"};
constexpr std::array<std::uint8_t,13> supported{{1,1,0,0,1,1,0,1,1,1,1,1,1}};
constexpr const char16_t* fallback_names[]={nullptr,nullptr,u"Vietnamese(vi_VN)",u"Korean(ko_KR)",nullptr,nullptr,u"Thai(th_TH)",nullptr,nullptr,nullptr,nullptr,nullptr,nullptr};
bool read(const recovered::StartupEnvironment& e,const char* n,void* p,std::uint32_t z,bool exact=true){
    return recovered::read_binary_setting_inferred(e,recovered::RegistryArea::neptune,n,p,z,exact);
}
void erase(const recovered::StartupEnvironment& e,const char* n){e.delete_value(e.context,recovered::RegistryArea::neptune,n);}
struct Buffer {
    const config::FileApi& api;
    std::uint8_t* data=nullptr;
    std::uint32_t size=0;
    ~Buffer(){if(data)api.release(api.context,data);}
    bool read(const void* path,bool wide=false){return config::read_whole_file(api,path,wide,data,size);}
};
}
std::uint32_t preferred_language(const char16_t* list) noexcept {
    for(auto* p=list;*p;){
        for(std::uint32_t i=0;i<13;++i){
            if(p[0]==codes[i][0] && p[1]==codes[i][1] && (p[2]==u'-' || p[2]==0))return i;
        }
        while(*p)++p;
        ++p;
    }
    return 1;
}
std::uint32_t query_preferred_language(const LanguageApi& a){
    std::uint32_t count=0,size=0;
    if(!a.preferred(a.user,8,&count,nullptr,&size) || size<7)return 1;
    std::vector<char16_t> list(size);
    if(!a.preferred(a.user,8,&count,list.data(),&size))return 1;
    return preferred_language(list.data());
}
void initialize_choices(settings::State& s,LanguageNames& names,std::uint32_t preferred){
    s.language_id=preferred;
    names=render_selection::original_languages;
    s.language_map=render_selection::original_language_map;
    s.fallback_supported=supported;
    s.language.count=13;s.language.current=1;
    for(std::int16_t i=0;i<s.language.count;++i){
        if(static_cast<std::uint32_t>(s.language_map[i])==preferred){s.language.current=static_cast<std::uint16_t>(i);break;}
    }
    s.style.count=20;s.style.current=0;
    s.menu_key.current=0x24;s.exit_key.current=0x23;
}
void load_choices(settings::State& s,const recovered::StartupEnvironment& e){
    for(const auto* n:{"remember_lm","lang_index","lang_index_v2","lang_index_v3","lang_index_v4"})erase(e,n);
    if(read(e,"lang_index_v5",&s.language.current,2))
        s.language.current=recovered::clamp_index_bits_inferred(s.language.current,static_cast<std::uint16_t>(s.language.count));
    s.language_id=static_cast<std::uint32_t>(s.language_map[static_cast<std::int16_t>(s.language.current)]);
    if(read(e,"menu_style_index",&s.style.current,2))
        s.style.current=recovered::clamp_index_bits_inferred(s.style.current,static_cast<std::uint16_t>(s.style.count));
    read(e,"menu_hotkey",&s.menu_key.current,2);
    read(e,"exit_hotkey",&s.exit_key.current,2);
}
void load_render_options(render_options::State& s,std::uint8_t& producer_mode,const recovered::StartupEnvironment& e){
    // Native copy is 20 bytes, not sizeof(resolution): preserve the last unit.
    std::memcpy(s.resolution.data(),u"0000x0000",20);
    s.custom_resolution=0;s.topmost=1;s.transparent=0;s.monitor=0x7fff;
    s.draw_fps=1;s.fps_limit=3000;s.multi_processor=1;producer_mode=0;
    erase(e,"fusion_stream");erase(e,"enable_vsync");erase(e,"draw_speed");
    read(e,"custom_resolution_enable",&s.custom_resolution,1);
    read(e,"custom_resolution",s.resolution.data(),22,false);
    read(e,"topmost_window",&s.topmost,1);
    read(e,"transparent_window",&s.transparent,1);
    read(e,"monitor_index",&s.monitor,2);
    read(e,"draw_fps",&s.draw_fps,1);
    read(e,"fps_limit",&s.fps_limit,2);
    read(e,"muti_processor",&s.multi_processor,1); // Original spelling.
    erase(e,"heino1_delay_pct");
}
void apply_fallback_names(settings::State& s,LanguageNames& names){
    s.fallback_font=1;
    for(std::int16_t i=0;i<s.language.count;++i){
        const auto* replacement=fallback_names[s.language_map[i]];
        if(replacement)names[i]=replacement;
    }
}
void select_fallback_language(settings::State& s){
    if(s.fallback_supported[s.language_id])return;
    for(std::int16_t i=0;i<s.language.count;++i){
        if(s.language_map[i]==1){s.language.current=s.language.requested=static_cast<std::uint16_t>(i);s.language_id=1;break;}
    }
}
FontStatus load_font(Font& font,settings::State& settings,LanguageNames& names,const std::string& directory,
                     const config::FileApi& files,const FontSystem& system,startup_core::ByteView packaged_font){
    for(const auto* old:{"\\HarmonyOS_Sans_SC_Regular.ttf","\\HarmonyOS_Sans_SC_Regular20261003.ttf"}){
        const auto path=directory+old;
        if(system.exists(system.user,path.c_str(),false))files.remove(files.context,path.c_str());
    }
    const auto source=directory+"\\nepfont.bin";
    std::uint64_t source_size=0,write_time=0;
    const bool attributes=system.attributes(system.user,source.c_str(),&source_size,&write_time);
    std::array<char,260> temporary{};
    const auto temp_result=system.temp_path(system.user,260,temporary.data());
    const auto cache_path=temp_result?std::string(temporary.data())+"nepfont.tmp":std::string{};
    if(temp_result && attributes){
        Buffer cache{files};
        startup_core::ByteView data{};
        if(cache.read(cache_path.c_str()) && startup_core::cached_font_matches({cache.data,cache.size},source_size,write_time,data)){
            font.bytes.assign(data.data,data.data+data.size);font.source=FontSource::cache;
        }
    }
    if(font.bytes.empty()){
        Buffer compressed{files};
        if(compressed.read(source.c_str())){
            auto decoded=startup_core::unpack_nlzm({compressed.data,compressed.size});
            if(decoded.ok && decoded.bytes.size()>=0x100000u){
                font.bytes=std::move(decoded.bytes);font.source=FontSource::compressed;
                if(temp_result && attributes){
                    auto cache=startup_core::encode_font_cache({font.bytes.data(),font.bytes.size()},source_size,write_time);
                    config::write_whole_file(files,cache_path.c_str(),cache.data(),static_cast<std::uint32_t>(cache.size()));
                }
            }
        }
    }
    if(font.bytes.empty()&&packaged_font.data&&packaged_font.size>=0x100000u){
        font.bytes.assign(packaged_font.data,packaged_font.data+packaged_font.size);
        font.source=FontSource::packaged;
    }
    if(!font.bytes.empty())return FontStatus::ready;
    apply_fallback_names(settings,names);
    std::array<char16_t,260> folder{};
    if(system.fonts_path(system.user,folder.data())!=0)return FontStatus::system_path_missing;
    std::u16string path=std::u16string(folder.data())+u"\\msyh.ttf";
    if(!system.exists(system.user,path.c_str(),true)){
        path=std::u16string(folder.data())+u"\\msyh.ttc";
        if(!system.exists(system.user,path.c_str(),true))return FontStatus::system_path_missing;
    }
    select_fallback_language(settings);
    Buffer fallback{files};
    if(!fallback.read(path.c_str(),true) || fallback.size<0x100000u)return FontStatus::system_read_failed;
    font.bytes.assign(fallback.data,fallback.data+fallback.size);font.source=FontSource::system;
    return FontStatus::ready;
}
}
