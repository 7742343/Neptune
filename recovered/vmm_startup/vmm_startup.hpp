#pragma once
#include "../vmm_runtime/vmm_runtime.hpp"
#include "../persistent_messages/persistent_messages.hpp"
#include <array>
#include <atomic>
#include <string>

namespace neptune::vmm_startup {
// Native EFF5..F1C8 only. Device optimization and target discovery are separate
// original stages, not implied by a successful InitializeEx return.
class Arguments {
public:
    Arguments(const std::string& data_directory,bool mmap_exists);
    Arguments(const Arguments&)=delete;
    Arguments& operator=(const Arguments&)=delete;
    const char* const* data() const noexcept{return values_.data();}
    std::uint32_t size() const noexcept{return count_;}
private:
    std::string mmap_;
    std::array<const char*,9> values_;
    std::uint32_t count_;
};
struct InitializationApi {
    void* user;
    memory::Handle(*initialize)(void*,std::uint32_t,const char*const*,void**);
    void(*release_error)(void*,void*); // actual LocalFree, not VMMDLL_MemFree
    void(*retry)(void*,const char16_t*); // A91EC, seconds=5, choice=1
    void(*wait)(void*);                  // WaitForSingleObject(event,INFINITE)
    void(*close_event)(void*);
};
// The handle is published on EVERY InitializeEx result, including null. The
// original language is sampled for each failed attempt, before LocalFree.
void initialize(memory::Handle&,const std::uint32_t& language,
                const Arguments&,const InitializationApi&);

// Stable process-lifetime owner. The one native startup producer and its render
// thread share the actual message view / close_requested byte. No fake device
// or test backend is selected by this class; it calls the checked original DLL.
class Owner {
public:
    Owner(memory::Handle&,const std::uint32_t& language,std::uint8_t& close_requested,
          messages::View,const messages::Api&) noexcept;
    Owner(const Owner&)=delete;
    Owner& operator=(const Owner&)=delete;
    void initialize_device(const std::string& data_directory);
    void retry();  // C640
    void cancel(); // C65C: requests UI shutdown, does not signal the event
private:
    memory::Handle& handle_;
    const std::uint32_t& language_;
    std::uint8_t& close_requested_;
    messages::View messages_;
    messages::Api message_api_;
    HANDLE retry_event_=nullptr;
    static std::atomic<Owner*> active_;
    static void accept();
    static void reject();
};
}
