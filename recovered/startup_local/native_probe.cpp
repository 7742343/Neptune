#include "startup_local.hpp"
#include "../config_defaults/win32_storage.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace S=neptune::startup_local;
namespace C=neptune::config;
namespace fs=std::filesystem;
namespace {
void check(bool value,const char* message){if(!value){std::cerr<<message<<'\n';std::exit(2);}}
void allocation_failure(std::size_t){std::abort();}
std::uint32_t isolated_temp(void* p,std::uint32_t capacity,char* out){
    const auto& path=*static_cast<std::string*>(p);
    check(path.size()+1<=capacity,"temporary path length");std::memcpy(out,path.c_str(),path.size()+1);
    return static_cast<std::uint32_t>(path.size());
}
std::vector<std::uint8_t> read(const fs::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};}
}
int main(int argc,char** argv){
    if(argc!=3)return 1;
    const fs::path root=fs::path(argv[2])/std::to_string(GetCurrentProcessId());
    fs::create_directories(root);const auto data=root/"data",temp=root/"temp";
    fs::create_directories(data);fs::create_directories(temp);
    fs::copy_file(argv[1],data/"nepfont.bin");
    std::string temporary=temp.string()+"\\";
    C::Win32StorageContext storage{GetProcessHeap(),HKEY_CURRENT_USER,"Software\\NeptuneRecoveryTests\\StartupLocal",allocation_failure};
    auto files=C::make_win32_file_api(storage);auto system=S::windows_font_system();system.user=&temporary;system.temp_path=isolated_temp;
    neptune::settings::State settings{};S::LanguageNames names{};
    S::initialize_choices(settings,names,2);
    std::ofstream(data/"HarmonyOS_Sans_SC_Regular.ttf")<<"isolated legacy file";
    std::ofstream(data/"HarmonyOS_Sans_SC_Regular20261003.ttf")<<"isolated legacy file";
    S::Font first;check(S::load_font(first,settings,names,data.string(),files,system)==S::FontStatus::ready,"source font failed");
    check(first.source==S::FontSource::compressed&&first.bytes.size()==9268740,"source font size/type mismatch");
    check(!fs::exists(data/"HarmonyOS_Sans_SC_Regular.ttf")&&!fs::exists(data/"HarmonyOS_Sans_SC_Regular20261003.ttf"),"legacy font cleanup");
    check(settings.fallback_font==0&&settings.language_id==2,"compressed path modified language");
    const auto cache=read(temp/"nepfont.tmp");check(cache.size()==first.bytes.size()+24,"cache write failed");
    S::Font second;check(S::load_font(second,settings,names,data.string(),files,system)==S::FontStatus::ready,"cache font failed");
    check(second.source==S::FontSource::cache&&second.bytes==first.bytes,"cache bytes mismatch");
    {
        std::fstream f(temp/"nepfont.tmp",std::ios::binary|std::ios::in|std::ios::out);
        f.put('X');
    }
    S::Font third;check(S::load_font(third,settings,names,data.string(),files,system)==S::FontStatus::ready,"cache miss failed");
    check(third.source==S::FontSource::compressed&&third.bytes==first.bytes,"bad cache not re-decoded");
    fs::rename(data/"nepfont.bin",data/"nepfont.bin.saved");
    S::Font fourth;check(S::load_font(fourth,settings,names,data.string(),files,system)==S::FontStatus::ready,"system fallback failed");
    check(fourth.source==S::FontSource::system&&fourth.bytes.size()>=0x100000,"system font bytes");
    check(settings.fallback_font==1&&settings.language_id==1&&settings.language.current==1&&settings.language.requested==1,"fallback language");
    check(std::u16string(names[2])==u"Vietnamese(vi_VN)"&&std::u16string(names[3])==u"Korean(ko_KR)"&&std::u16string(names[6])==u"Thai(th_TH)","fallback names");
    const auto preferred=S::query_preferred_language(S::windows_language_api());check(preferred<13,"native preferred UI language");
    std::cout<<"{\"status\":\"PASS\",\"font_source_bytes\":"<<first.bytes.size()<<",\"cache_bytes\":"<<cache.size()
       <<",\"cache_roundtrip\":true,\"invalid_cache_redecoded\":true,\"actual_system_font\":true,\"system_font_bytes\":"<<fourth.bytes.size()
       <<",\"preferred_language\":"<<preferred<<",\"fallback_language\":1,\"fallback_names\":3,\"isolated_temp\":true,\"whole_application\":false}"<<std::endl;
}
