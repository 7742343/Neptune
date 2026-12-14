#include "native_services.hpp"
#include "../notifications/notifications_win32.hpp"
#include "../text_format/text_format.hpp"
#include "../text_format_ansi/text_format_ansi.hpp"
#include "../data/recovered_multilingual_tables.h"
#include <cstring>
#include <initializer_list>
#include <stdexcept>
#include <utility>
#include <intrin.h>

namespace neptune::application {
namespace {
[[noreturn]] void fast_fail(std::uint32_t code){
#if defined(_MSC_VER)
    __fastfail(code);
#else
    __asm__ volatile("int $0x29" : : "c"(code) : "memory");
    __builtin_unreachable();
#endif
}
#if defined(_MSC_VER)
__forceinline
#else
__attribute__((always_inline)) inline
#endif
std::uintptr_t caller(){
#if defined(_MSC_VER)
    return reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    return reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
}
const char16_t* wide(const std::uint16_t* p){return reinterpret_cast<const char16_t*>(p);}
}
std::atomic<NativeServices*> NativeServices::active_{nullptr};
NativeServices::Lock::Lock(){
    if(!InitializeCriticalSectionEx(&value,0xffffff,0x1000000))fast_fail(7);
}
NativeServices::Lock::~Lock(){DeleteCriticalSection(&value);}
NativeServices::NativeServices(std::string directory,std::string exe,
    const std::array<std::uint8_t,16>& iv,RegistryPaths registry)
    :directory_(std::move(directory)),exe_name_(std::move(exe)),
     registry_paths_(std::move(registry)),device_iv_(iv){
    NativeServices* empty=nullptr;
    if(!active_.compare_exchange_strong(empty,this))
        throw std::logic_error("one native allocation-failure owner per process");
    heap_=HeapCreate(0,0,0); // B42E0: original private heap, not GetProcessHeap.
    if(!heap_)oom(0,0);
    LARGE_INTEGER frequency{};
    if(!QueryPerformanceFrequency(&frequency)||(divisor_=frequency.QuadPart/1000)==0)fast_fail(7);
    file_context_={heap_,registry_paths_.root,registry_paths_.neptune.c_str(),allocation_failure};
    files_=config::make_win32_file_api(file_context_);
    diagnostics_.emplace(font::RasterMemory{this,allocate,release,memory_failure});
    diagnostics_->start(directory_); // CDC1, before language/font initialization.
}
NativeServices::~NativeServices(){
    diagnostics_.reset(); // Drain/join before the shared private heap goes away.
    NativeServices* self=this;active_.compare_exchange_strong(self,nullptr);
    if(heap_)HeapDestroy(heap_);
}
void* NativeServices::allocate(void* user,std::size_t size){
    auto& self=*static_cast<NativeServices*>(user);
    if(auto* p=HeapAlloc(self.heap_,0,size))return p;
    self.oom(size,caller());
}
void NativeServices::release(void* user,void* data){
    if(data)HeapFree(static_cast<NativeServices*>(user)->heap_,0,data);
}
void* NativeServices::resize(void* data,std::size_t size){
    if(!data)return allocate(this,size);
    if(auto* p=HeapReAlloc(heap_,0,data,size))return p;
    oom(size,caller());
}
void* NativeServices::host_allocate(void* user,std::uint32_t size){return allocate(user,size);}
void NativeServices::memory_failure(void*,const char*){fast_fail(7);}
void NativeServices::allocation_failure(std::size_t size){
    auto* self=active_.load();if(!self)fast_fail(7);self->oom(size,caller());
}
std::int64_t NativeServices::clock(void* user){
    LARGE_INTEGER now{};QueryPerformanceCounter(&now);
    return frame::performance_ticks(now.QuadPart,static_cast<NativeServices*>(user)->divisor_);
}
void NativeServices::enter(void* user){EnterCriticalSection(&static_cast<NativeServices*>(user)->message_lock_.value);}
void NativeServices::leave(void* user){LeaveCriticalSection(&static_cast<NativeServices*>(user)->message_lock_.value);}
const char* NativeServices::subkey(recovered::RegistryArea area)const{
    return area==recovered::RegistryArea::neptune?registry_paths_.neptune.c_str():registry_paths_.microsoft.c_str();
}
std::uint32_t NativeServices::attributes(void*,const char* path){return GetFileAttributesA(path);}
std::int32_t NativeServices::get(void* user,recovered::RegistryArea area,const char* key,void* data,std::uint32_t* size){
    auto& self=*static_cast<NativeServices*>(user);DWORD count=*size;
    const auto status=RegGetValueA(self.registry_paths_.root,self.subkey(area),key,RRF_RT_REG_BINARY,nullptr,data,&count);
    *size=count;return status;
}
std::int32_t NativeServices::set(void* user,recovered::RegistryArea area,const char* key,const void* data,std::uint32_t size){
    auto& self=*static_cast<NativeServices*>(user);
    return RegSetKeyValueA(self.registry_paths_.root,self.subkey(area),key,REG_BINARY,data,size);
}
std::int32_t NativeServices::erase(void* user,recovered::RegistryArea area,const char* key){
    auto& self=*static_cast<NativeServices*>(user);return RegDeleteKeyValueA(self.registry_paths_.root,self.subkey(area),key);
}
Services NativeServices::services(){
    return {{this,allocate,release,memory_failure},*this,files_,
        {this,attributes,get,set,erase,nullptr,nullptr}, // no account/cache worker
        {this,allocate,release,clock,enter,leave},notifications::make_win32_memory(files_),
        device_iv_,divisor_,{this,host_allocate,release},
        recovered::make_win32_process_lookup_environment(),&shutdown_flags_};
}
void NativeServices::bind(Owner& owner){
    if(application_||&owner.shutdown_flags!=&shutdown_flags_)
        throw std::logic_error("native services require the canonical application shutdown owner");
    application_=&owner;owner.initialization.user=this;owner.initialization.fatal=render_failure;
    owner.session.window.instance=GetModuleHandleA(nullptr);owner.session.clock.divisor=divisor_;
    FILETIME seed{};GetSystemTimeAsFileTime(&seed);owner.session.clock.palette.random_seed=seed.dwLowDateTime;
}
void NativeServices::bind_render_environment(render_runtime::Environment& environment){
    environment.resources.language_lock=ui::windows_synchronization(&language_lock_.value);
    environment.status_lock=ui::windows_synchronization(&status_lock_.value);
    environment.render=render_session::windows_system();environment.counter=frame::windows_counter();
    environment.hotkey_clock=hotkeys::windows_clock();
    environment.draw_failures={this,draw_failure};
}
std::uint32_t NativeServices::language()const noexcept{return application_?application_->settings.language_id:0;}
void NativeServices::publish_status(const char16_t* const* formats,const std::uint64_t* arguments){
    if(!application_)throw std::logic_error("status publication requires the application owner");
    EnterCriticalSection(&status_lock_.value);
    struct Unlock {CRITICAL_SECTION* lock;~Unlock(){LeaveCriticalSection(lock);}} unlock{&status_lock_.value};
    for(unsigned i=0;i<13;++i){
        text::format(status_text_[i].data(),formats[i],arguments);
        status_labels_[i]=status_text_[i].data();
    }
    auto& status=application_->status;
    status.translations=status_labels_.data();
    status.displayed_generation=status.current_generation;
    const auto* selected=status.translations[language()];
    ui::set_status(status,selected,std::char_traits<char16_t>::length(selected));
}
void NativeServices::message_box(const char16_t* format,const std::uint64_t* arguments){
    auto* buffer=static_cast<char16_t*>(allocate(this,20000));
    const auto used=text::format(buffer,format,arguments);
    std::memcpy(buffer+used,u"\n\nUTC+8:",16);
    SYSTEMTIME utc{},local{};TIME_ZONE_INFORMATION zone{};zone.Bias=-480;
    GetSystemTime(&utc);SystemTimeToTzSpecificLocalTime(&zone,&utc,&local);
    const std::uint64_t fields[]={local.wYear,local.wMonth,local.wDay,local.wHour,local.wMinute,local.wSecond};
    text::format(buffer+used+8,u"%d-%02d-%02d %02d:%02d:%02d",fields);
    MessageBoxW(nullptr,reinterpret_cast<const wchar_t*>(buffer),L"Neptune",0x1000);
    release(this,buffer);
}
void NativeServices::render_failure(void* user,std::uint8_t code,std::uint32_t detail){
    auto& self=*static_cast<NativeServices*>(user);const std::uint64_t args[]={code,detail};
    self.message_box(wide(neptune_window_render_error[self.language()]),args);self.shutdown_.begin();
}
[[noreturn]] void NativeServices::draw_failure(void* user,geometry::DrawFailureKind kind,std::uint32_t value){
    auto& self=*static_cast<NativeServices*>(user);const std::uint64_t args[]={value};
    self.message_box(kind==geometry::DrawFailureKind::missing_texture
        ?u"Image %d Not Found":u"Unknown Render Command %d",args);
    fast_fail(7); // A3E25/A40DC/A433B: B2278 then INT29/7, not CAA4 success exit.
}
void NativeServices::fail(const resource_core::Failure& failure){
    if(failure.fastfail_code)fast_fail(failure.fastfail_code);
    if(failure.ui_error&&application_){
        render_session::report(application_->initialization,failure.ui_error,0);
    }
    // The remaining malformed-input domains have no normal original return.
    // Never convert them into a valid empty archive/atlas.
    fast_fail(7);
}
void NativeServices::write_oom(std::size_t size,std::uintptr_t address)noexcept{
    if(directory_.empty())return;
    char path[1024],line[1024];
    const auto pointer=[](const void* p){return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(p));};
    auto format=[](char* out,const char* f,std::initializer_list<std::uint64_t> args){return text_ansi::format(out,f,args.begin());};
    format(path,"%s\\crash",{pointer(directory_.c_str())});CreateDirectoryA(path,nullptr);
    SYSTEMTIME time{};GetSystemTime(&time);
    format(path,"%s\\crash\\%04u%02u%02u_%02u%02u%02u_%lu_OOM.crash",{pointer(directory_.c_str()),
        time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,GetCurrentThreadId()});
    const auto file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,0x80000080,nullptr);
    if(file==INVALID_HANDLE_VALUE)return;
    auto write=[&](const char* f,std::initializer_list<std::uint64_t> args){
        const auto length=format(line,f,args);DWORD written=0;WriteFile(file,line,length,&written,nullptr);
    };
    write("time_utc=%04u-%02u-%02u %02u:%02u:%02u\n",{time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond});
    write("pid=%lu\ncrashed_tid=%lu\n",{GetCurrentProcessId(),GetCurrentThreadId()});
    write("exception_code=E004F4F4D\nexception_type=OUT_OF_MEMORY\n",{});
    write("requested_size=%llu\n",{size});
    if(address)write("caller_rva=+0x%X\n",{static_cast<std::uint32_t>(address-reinterpret_cast<std::uintptr_t>(GetModuleHandleA(nullptr)))});
    write("exe_name=%s\n",{pointer(exe_name_.empty()?"":exe_name_.c_str())});
    // As in the recovered macro-style original, this is the current build's
    // compile time, not a claim that this executable was built on Nov11.
    write("compile_time=%s %s\n",{pointer(__DATE__),pointer(__TIME__)});
    MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);GlobalMemoryStatusEx(&memory);
    write("hw_mem=total=%lluMB avail=%lluMB\n",{memory.ullTotalPhys>>20,memory.ullAvailPhys>>20});
    write("vm_mem=total=%lluMB avail=%lluMB\n",{memory.ullTotalVirtual>>20,memory.ullAvailVirtual>>20});
    write("mem_load=%lu%%\n",{memory.dwMemoryLoad});CloseHandle(file);
}
[[noreturn]] void NativeServices::oom(std::size_t size,std::uintptr_t address){
    std::uint8_t expected=0;if(!oom_started_.compare_exchange_strong(expected,1))Sleep(INFINITE);
    write_oom(size,address);
    MessageBoxW(nullptr,reinterpret_cast<const wchar_t*>(neptune_out_of_memory_message[language()]),
        reinterpret_cast<const wchar_t*>(neptune_out_of_memory_title[language()]),0x1010);
    shutdown_.begin();
}
}
