#include "vmm_runtime.hpp"
#include <filesystem>
#include <string>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace neptune::vmm_runtime {
namespace {
static_assert(sizeof(void*)==8,"Recovered Win64 binding only");
const std::array<Descriptor,export_count> description={{
#define NEPTUNE_EXPORT(name,slot,required,library) {#name,slot,required,Library::library},
#include "exports.inc"
#undef NEPTUNE_EXPORT
}};
struct Runtime {
    HMODULE leechcore=nullptr,vmm=nullptr;Table table{};bool attempted=false,available=false;
} state;

BOOL WINAPI initialize_critical_section(LPCRITICAL_SECTION section){return ::InitializeCriticalSectionEx(section,0x00ffffff,0x01000000);}
bool replace_critical_section(HMODULE module){
    // B1F98 is applied to the PE64 libraries loaded by
    // Windows. It searches KERNEL32.dll / InitializeCriticalSection and swaps
    // that IAT slot under VirtualProtect, preserving the old slot value.
    auto* base=reinterpret_cast<BYTE*>(module);auto* dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return false;
    auto* nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC)return false;
    const auto imports=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if(!imports.VirtualAddress||!imports.Size)return false;
    auto* descriptor=reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base+imports.VirtualAddress);
    for(;descriptor->Name;++descriptor){
        if(_stricmp(reinterpret_cast<const char*>(base+descriptor->Name),"KERNEL32.dll"))continue;
        auto* slot=reinterpret_cast<IMAGE_THUNK_DATA64*>(base+descriptor->FirstThunk);
        auto* name=descriptor->OriginalFirstThunk?reinterpret_cast<IMAGE_THUNK_DATA64*>(base+descriptor->OriginalFirstThunk):nullptr;
        const auto original=reinterpret_cast<ULONG_PTR>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"InitializeCriticalSection"));
        for(;slot->u1.Function;++slot){
            bool match=false;
            if(name){
                if(!(name->u1.Ordinal&IMAGE_ORDINAL_FLAG64)){
                    auto* entry=reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base+name->u1.AddressOfData);
                    match=std::strcmp(reinterpret_cast<const char*>(entry->Name),"InitializeCriticalSection")==0;
                }
                ++name;
            }else match=slot->u1.Function==original;
            if(!match)continue;
            DWORD previous=0,ignored=0;
            if(!VirtualProtect(&slot->u1.Function,8,PAGE_READWRITE,&previous))return false;
            slot->u1.Function=reinterpret_cast<ULONG_PTR>(&initialize_critical_section);
            VirtualProtect(&slot->u1.Function,8,previous,&ignored);return true;
        }
    }
    return false;
}
std::int32_t execute_read(memory::Handle handle,std::uint32_t){
    using Native=std::int32_t(*)(memory::Handle);
    return state.table.get<Native>(Export::VMMDLL_Scatter_ExecuteRead)(handle);
}
[[noreturn]] void missing_export_failure(){
#ifdef _MSC_VER
    __fastfail(0x20000000);
#else
    __asm__ volatile("int $0x29" : : "c"(0x20000000) : "memory");
    __builtin_unreachable();
#endif
}
}
const std::array<Descriptor,export_count>& descriptors(){return description;}
const Table& exports(){return state.table;}
bool ready(){return state.available;}
LoadResult load_checked(const wchar_t* directory){
    LoadResult result{};
    if(!directory){result.validation_error=ERROR_INVALID_PARAMETER;return result;}
    if(state.attempted){result.validation_error=ERROR_ALREADY_INITIALIZED;return result;}
    const std::filesystem::path root(directory);
    const auto lc=(root/L"leechcore.dll").lexically_normal().wstring();
    const auto vmm=(root/L"vmm.dll").lexically_normal().wstring();
    state.attempted=true;
    state.leechcore=LoadLibraryExW(lc.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
    if(!state.leechcore){result.library_error=0x100000000ULL|GetLastError();return result;}
    result.iat_replacements+=replace_critical_section(state.leechcore);
    state.vmm=LoadLibraryExW(vmm.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
    if(!state.vmm){result.library_error=0x200000000ULL|GetLastError();return result;}
    result.iat_replacements+=replace_critical_section(state.vmm);
    for(std::size_t i=0;i<description.size();++i){
        const auto& item=description[i];const auto module=item.library==Library::vmm?state.vmm:state.leechcore;
        const auto function=GetProcAddress(module,item.name);
        state.table.addresses[i]=reinterpret_cast<std::uintptr_t>(function);
        if(function){++result.resolved;result.required_resolved+=item.required;}
        else if(item.required){result.missing_required_export=item.name;return result;}
    }
    state.available=true;result.ready=true;return result;
}
LoadResult load_original(const wchar_t* directory){
    const auto result=load_checked(directory);
    if(result.missing_required_export)missing_export_failure();
    return result;
}
bool bind_memory(memory::System& output,std::uint32_t optimization){
    if(!state.available)return false;
    memory::System system{};system.optimization=optimization;auto& operations=system.operations[0];
    operations.initialize=state.table.get<decltype(operations.initialize)>(Export::VMMDLL_Scatter_Initialize);
    operations.clear=state.table.get<decltype(operations.clear)>(Export::VMMDLL_Scatter_Clear);
    operations.close=state.table.get<decltype(operations.close)>(Export::VMMDLL_Scatter_CloseHandle);
    operations.execute=state.table.get<decltype(operations.execute)>(Export::VMMDLL_Scatter_Execute);
    operations.execute_read=execute_read;
    operations.prepare_read=state.table.get<decltype(operations.prepare_read)>(Export::VMMDLL_Scatter_PrepareEx);
    // Original 5EACD8, not 5EACD0: input buffer is retained until execution.
    operations.prepare_write=state.table.get<decltype(operations.prepare_write)>(Export::VMMDLL_Scatter_PrepareWriteEx);
    output=system;return true;
}
display::MemReadEx mem_read_ex(){return state.available?state.table.get<display::MemReadEx>(Export::VMMDLL_MemReadEx):nullptr;}
memory::Refresh refresh_binding(memory::Handle handle,void* user,void(*failed_notice)(void*,std::uint64_t)){
    return {handle,state.table.get<ConfigSet>(Export::VMMDLL_ConfigSet),user,failed_notice};
}
}
