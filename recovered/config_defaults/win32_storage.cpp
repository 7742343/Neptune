#include "win32_storage.hpp"
#include <atomic>
#include <cstdlib>

namespace neptune::config {
namespace {
FileHandle open(void*,const void* path,bool wide,bool write) {
    const DWORD access=write?GENERIC_WRITE:GENERIC_READ;
    const DWORD mode=write?CREATE_ALWAYS:OPEN_EXISTING;
    const DWORD sharing=FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE;
    const auto h=wide?CreateFileW(static_cast<const wchar_t*>(path),access,sharing,nullptr,mode,FILE_ATTRIBUTE_NORMAL,nullptr)
                     :CreateFileA(static_cast<const char*>(path),access,sharing,nullptr,mode,FILE_ATTRIBUTE_NORMAL,nullptr);
    return reinterpret_cast<FileHandle>(h);
}
bool last_open_missing(void*) {
    return GetLastError() == ERROR_FILE_NOT_FOUND;
}
FileHandle lock_writer(void*, const ConfigPath& destination) {
    auto lock = destination;
    lock += L".lock";
    // CREATE_NEW leaves any pre-existing file untouched. Windows removes only
    // our lock on handle close, including when the owning process terminates.
    return reinterpret_cast<FileHandle>(CreateFileW(lock.c_str(), DELETE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr));
}
void discard_temp(void*, const ConfigPath& path) { DeleteFileW(path.c_str()); }
FileHandle create_temp(void*, const ConfigPath& destination, ConfigPath& temp) {
    static std::atomic<unsigned long> serial{0};
    const auto prefix = destination.native() + L".tmp." + std::to_wstring(GetCurrentProcessId()) + L".";
    for (int attempt = 0; attempt < 32; ++attempt) {
        temp = prefix + std::to_wstring(++serial);
        const auto file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) return reinterpret_cast<FileHandle>(file);
        if (GetLastError() != ERROR_FILE_EXISTS) break;
    }
    return invalid_file;
}
bool flush_close(void*, FileHandle file) {
    const auto handle = reinterpret_cast<HANDLE>(file);
    const bool flushed = FlushFileBuffers(handle) != 0;
    return CloseHandle(handle) != 0 && flushed;
}
bool publish(void*, const ConfigPath& temp, const ConfigPath& destination, bool replace) {
    // A concurrent first save must never be overwritten by our stale empty snapshot.
    DWORD flags = MOVEFILE_WRITE_THROUGH;
    if (replace) flags |= MOVEFILE_REPLACE_EXISTING;
    return MoveFileExW(temp.c_str(), destination.c_str(), flags) != 0;
}
bool size(void*,FileHandle h,std::uint64_t* result) {
    LARGE_INTEGER n{};
    if(!GetFileSizeEx(reinterpret_cast<HANDLE>(h),&n))return false;
    *result=static_cast<std::uint64_t>(n.QuadPart);return true;
}
bool read(void*,FileHandle h,void* p,std::uint32_t n,std::uint32_t* got) {
    DWORD count=0;const auto ok=ReadFile(reinterpret_cast<HANDLE>(h),p,n,&count,nullptr);*got=count;return ok!=0;
}
bool write(void*,FileHandle h,const void* p,std::uint32_t n,std::uint32_t* put) {
    DWORD count=0;const auto ok=WriteFile(reinterpret_cast<HANDLE>(h),p,n,&count,nullptr);*put=count;return ok!=0;
}
void close(void*,FileHandle h){CloseHandle(reinterpret_cast<HANDLE>(h));}
void remove(void*,const char* path){DeleteFileA(path);}
std::uint8_t* allocate(void* p,std::size_t n) {
    auto& c=*static_cast<Win32StorageContext*>(p);
    auto* value=static_cast<std::uint8_t*>(HeapAlloc(c.heap,0,n));
    if(value)return value;
    c.allocation_failure(n);std::abort();
}
void release(void* p,std::uint8_t* b){HeapFree(static_cast<Win32StorageContext*>(p)->heap,0,b);}
std::int32_t get_binary(void* p,recovered::RegistryArea area,const char* name,void* data,std::uint32_t* size) {
    auto& c=*static_cast<Win32StorageContext*>(p);
    if(area!=recovered::RegistryArea::neptune)return ERROR_INVALID_PARAMETER;
    DWORD count=*size;
    const auto status=RegGetValueA(c.registry_root,c.registry_subkey,name,RRF_RT_REG_BINARY,nullptr,data,&count);
    *size=count;return status;
}
std::int32_t set_binary(void* p,recovered::RegistryArea area,const char* name,const void* data,std::uint32_t size) {
    auto& c=*static_cast<Win32StorageContext*>(p);
    if(area!=recovered::RegistryArea::neptune)return ERROR_INVALID_PARAMETER;
    return RegSetKeyValueA(c.registry_root,c.registry_subkey,name,REG_BINARY,data,size);
}
std::int32_t delete_value(void* p,recovered::RegistryArea area,const char* name) {
    auto& c=*static_cast<Win32StorageContext*>(p);
    if(area!=recovered::RegistryArea::neptune)return ERROR_INVALID_PARAMETER;
    return RegDeleteKeyValueA(c.registry_root,c.registry_subkey,name);
}
}
FileApi make_win32_file_api(Win32StorageContext& c) {
    return {&c,open,size,read,write,close,remove,allocate,release,
            last_open_missing,create_temp,flush_close,publish,discard_temp,lock_writer};
}
recovered::StartupEnvironment make_win32_config_registry(Win32StorageContext& c) {
    return {&c,nullptr,get_binary,set_binary,delete_value,nullptr,nullptr};
}
} // namespace neptune::config
