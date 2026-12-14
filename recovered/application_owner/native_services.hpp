#pragma once
#include "application_owner.hpp"
#include "../config_defaults/win32_storage.hpp"
#include "local_diagnostics.hpp"

namespace neptune::application {
struct RegistryPaths {
    HKEY root=HKEY_LOCAL_MACHINE;
    std::string neptune="SOFTWARE\\Neptune";
    std::string microsoft="SOFTWARE\\Microsoft";
};

// Real process-lifetime services, not a probe's successful/no-op callbacks.
// Original heap B42E0; B46F0/B4E5C/B4DD4 allocation; B270C clock;
// B4724/B478C OOM, B2278 render-error display and CAA4 termination.
// Default registry roots are original. An explicit alternate root is useful
// for isolated native tests without writing the user's Neptune settings.
class NativeServices final:public resource_core::FailurePolicy {
    struct Lock {
        CRITICAL_SECTION value{};
        Lock();~Lock();
    } message_lock_,language_lock_,status_lock_;
    std::string directory_,exe_name_;
    RegistryPaths registry_paths_;
    const std::array<std::uint8_t,16>& device_iv_;
    HANDLE heap_=nullptr;
    std::int64_t divisor_=0;
    std::atomic<std::uint64_t> shutdown_flags_{0};
    recovered::Win32ShutdownOwner shutdown_{shutdown_flags_};
    std::atomic<std::uint8_t> oom_started_{0};
    Owner* application_=nullptr;
    std::array<std::array<char16_t,256>,13> status_text_{}; // original5E8F00
    std::array<const char16_t*,13> status_labels_{};        // original5EA900
    config::Win32StorageContext file_context_{};
    config::FileApi files_{};
    std::optional<LocalDiagnostics> diagnostics_;
    static std::atomic<NativeServices*> active_;
    static void* allocate(void*,std::size_t);
    static void release(void*,void*);
    static void* host_allocate(void*,std::uint32_t);
    static void memory_failure(void*,const char*);
    static void allocation_failure(std::size_t);
    static std::int64_t clock(void*);
    static void enter(void*);static void leave(void*);
    static std::uint32_t attributes(void*,const char*);
    static std::int32_t get(void*,recovered::RegistryArea,const char*,void*,std::uint32_t*);
    static std::int32_t set(void*,recovered::RegistryArea,const char*,const void*,std::uint32_t);
    static std::int32_t erase(void*,recovered::RegistryArea,const char*);
    static void render_failure(void*,std::uint8_t,std::uint32_t);
    [[noreturn]] static void draw_failure(void*,geometry::DrawFailureKind,std::uint32_t);
    const char* subkey(recovered::RegistryArea)const;
    std::uint32_t language()const noexcept;
    void write_oom(std::size_t,std::uintptr_t)noexcept;
    [[noreturn]] void oom(std::size_t,std::uintptr_t);
    void message_box(const char16_t*,const std::uint64_t*);
public:
    NativeServices(std::string directory,std::string exe_name,
        const std::array<std::uint8_t,16>& device_iv,RegistryPaths={});
    ~NativeServices(); // after application and business owners/workers are gone
    NativeServices(const NativeServices&)=delete;
    NativeServices& operator=(const NativeServices&)=delete;
    Services services();
    // Bind once, before local startup or any worker. No ready bit is changed.
    void bind(Owner&);
    void bind_render_environment(render_runtime::Environment&);
    // Original2548/AAEDC status publication, under the renderer's SAME lock.
    // Formats all13 translations; changing language uses the same live owner.
    void publish_status(const char16_t* const* formats,const std::uint64_t* arguments);
    void* resize(void*,std::size_t);
    HANDLE heap()const noexcept{return heap_;}
    std::int64_t divisor()const noexcept{return divisor_;}
    std::atomic<std::uint64_t>& shutdown_flags()noexcept{return shutdown_flags_;}
    LocalDiagnostics& diagnostics()noexcept{return *diagnostics_;}
    void fail(const resource_core::Failure&)override;
};
}
