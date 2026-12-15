#include "startup_paths.hpp"
#include <array>
#include <algorithm>
#include <utility>
#include <windows.h>

namespace neptune::startup_local {
namespace {
constexpr std::uint32_t capacity=260;
using Buffer=std::array<char,capacity>;
bool valid_result(const Buffer& buffer, std::uint32_t length){
    return length && length < capacity &&
           std::find(buffer.begin(),buffer.end(),'\0') == buffer.begin()+length;
}
bool image_name(void*,char* out,std::uint32_t* size){
    DWORD n=*size;const auto ok=QueryFullProcessImageNameA(GetCurrentProcess(),0,out,&n);
    *size=n;return ok!=0;
}
std::uint32_t long_name(void*,const char* in,char* out,std::uint32_t n){return GetLongPathNameA(in,out,n);}
std::uint32_t windows_directory(void*,char* out,std::uint32_t n){return GetWindowsDirectoryA(out,n);}
bool exists(void*,const char* p){return GetFileAttributesA(p)!=INVALID_FILE_ATTRIBUTES;}
bool create_directory(void*,const char* p){return CreateDirectoryA(p,nullptr)!=0;}
bool dll_directory(void*,const char* p){return SetDllDirectoryA(p)!=0;}
}
PathStatus query_paths(const PathApi& api,Paths& output){
    Buffer image,expanded,windows;std::uint32_t size=capacity;
    // Unwritten bytes must not be mistaken for a terminator from an API.
    image.fill('!');expanded.fill('!');windows.fill('!');
    if(!api.image_name(api.user,image.data(),&size)||!valid_result(image,size))
        return PathStatus::image_name_failed;
    const auto length=api.long_name(api.user,image.data(),expanded.data(),capacity);
    if(!valid_result(expanded,length))return PathStatus::long_name_failed;
    Paths result;result.full_image_name=expanded.data();
    const auto slash=result.full_image_name.rfind('\\');
    if(slash==std::string::npos||slash+1==result.full_image_name.size())return PathStatus::invalid_path;
    result.basename_offset=slash+1;result.executable_directory=result.full_image_name.substr(0,slash);
    const auto windows_length=api.windows_directory(api.user,windows.data(),capacity);
    if(!valid_result(windows,windows_length))return PathStatus::windows_directory_failed;
    const std::string system=windows.data();const auto system_slash=system.rfind('\\');
    if(system_slash==std::string::npos||system_slash+1+7>=capacity)return PathStatus::invalid_path;
    result.runtime_directory=system.substr(0,system_slash+1)+"Neptune";
    output=std::move(result);return PathStatus::ready;
}
void install_runtime_directory(const Paths& paths,const PathApi& api){
    if(!api.exists(api.user,paths.runtime_directory.c_str()))api.create_directory(api.user,paths.runtime_directory.c_str());
    api.dll_directory(api.user,paths.runtime_directory.c_str());
}
PathStatus query_windows_paths(Paths& output,std::filesystem::path& package){
    std::wstring image(32768,L'\0');DWORD size=static_cast<DWORD>(image.size());
    if(!QueryFullProcessImageNameW(GetCurrentProcess(),0,image.data(),&size))
        return PathStatus::image_name_failed;
    image.resize(size);
    const auto wide_capacity=GetLongPathNameW(image.c_str(),nullptr,0);
    if(!wide_capacity)return PathStatus::long_name_failed;
    std::wstring expanded(wide_capacity,L'\0');
    const auto length=GetLongPathNameW(image.c_str(),expanded.data(),wide_capacity);
    if(!length||length>=wide_capacity)return PathStatus::long_name_failed;
    expanded.resize(length);
    const auto bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,expanded.data(),static_cast<int>(expanded.size()),nullptr,0,nullptr,nullptr);
    if(!bytes)return PathStatus::invalid_path;
    Paths result;result.full_image_name.resize(bytes);
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,expanded.data(),static_cast<int>(expanded.size()),result.full_image_name.data(),bytes,nullptr,nullptr))
        return PathStatus::invalid_path;
    const auto slash=result.full_image_name.rfind('\\');
    if(slash==std::string::npos||slash+1==result.full_image_name.size())return PathStatus::invalid_path;
    result.basename_offset=slash+1;result.executable_directory=result.full_image_name.substr(0,slash);
    Buffer windows{};
    const auto windows_length=GetWindowsDirectoryA(windows.data(),static_cast<UINT>(windows.size()));
    if(!windows_length||windows_length>=windows.size())return PathStatus::windows_directory_failed;
    const std::string system=windows.data();const auto system_slash=system.rfind('\\');
    if(system_slash==std::string::npos)return PathStatus::invalid_path;
    result.runtime_directory=system.substr(0,system_slash+1)+"Neptune";
    package=std::filesystem::path(expanded).parent_path();
    output=std::move(result);return PathStatus::ready;
}
PathApi windows_path_api()noexcept{return {nullptr,image_name,long_name,windows_directory,exists,create_directory,dll_directory};}
}
