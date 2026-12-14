#include "embree_runtime.hpp"
#include <string>
#ifdef _MSC_VER
#include <intrin.h>
#endif
namespace neptune::embree_runtime {
namespace {
const std::array<Descriptor,export_count> description={{
#define NEPTUNE_EMBREE_EXPORT(name,slot) {#name,slot},
#include "exports.inc"
#undef NEPTUNE_EMBREE_EXPORT
}};
Table table;bool available=false;
[[noreturn]] void missing_export(){
#ifdef _MSC_VER
    __fastfail(0x30000000);
#else
    __asm__ volatile("int $0x29" : : "c"(0x30000000) : "memory");
    __builtin_unreachable();
#endif
}
}
const std::array<Descriptor,export_count>& descriptors() noexcept{return description;}
const Table& exports() noexcept{return table;}
bool ready() noexcept{return available;}
namespace {
LoadResult bind_loaded(HMODULE module){
    LoadResult result;
    result.module=module;
    if(!result.module){result.error=GetLastError();return result;}
    available=false;
    for(std::size_t i=0;i<description.size();++i){
        const auto function=GetProcAddress(result.module,description[i].name);
        table.addresses[i]=reinterpret_cast<std::uintptr_t>(function);
        if(!function){result.missing=description[i].name;return result;}
        ++result.resolved;
    }
    available=true;result.ready=true;return result;
}
}
LoadResult load_checked(const char* directory){
    const auto path=std::string(directory)+"\\embree4.dll";
    return bind_loaded(LoadLibraryA(path.c_str()));
}
LoadResult load_checked(const wchar_t* directory){
    const auto path=std::wstring(directory)+L"\\embree4.dll";
    return bind_loaded(LoadLibraryExW(path.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH));
}
bool load_original(const char* directory){
    const auto result=load_checked(directory);
    if(result.missing)missing_export();
    return result.ready;
}
bool load_original(const wchar_t* directory){
    const auto result=load_checked(directory);
    if(result.missing)missing_export();
    return result.ready;
}
bool bind_queries(business_read_cycle::geometry::Intersect& intersect,
                  business_read_cycle::geometry::OcclusionApi& out) noexcept {
    if(!available)return false;
    intersect=table.get<business_read_cycle::geometry::Intersect>(Export::rtcIntersect1);
    out={table.get<decltype(out.one)>(Export::rtcOccluded1),
         table.get<decltype(out.four)>(Export::rtcOccluded4),
         table.get<decltype(out.eight)>(Export::rtcOccluded8),
         table.get<decltype(out.sixteen)>(Export::rtcOccluded16)};
    return true;
}
}
