#include "vmm_startup.hpp"
#include "labels.hpp"
#include "../text_format/text_format.hpp"
#include <cstring>
#include <vector>

namespace neptune::vmm_startup {
Arguments::Arguments(const std::string& directory,bool exists)
    :mmap_(directory+"\\mmap.txt"),values_{"","-device","fpga","-norefresh",
        "-arch","x64","-disable-symbols",nullptr,nullptr},count_(exists?9u:7u){
    if(exists){values_[7]="-memmap";values_[8]=mmap_.c_str();}
}
void initialize(memory::Handle& handle,const std::uint32_t& language,
                const Arguments& arguments,const InitializationApi& api){
    void* error=nullptr;
    std::uint32_t attempts=0;
    for(;;){
        handle=api.initialize(api.user,arguments.size(),arguments.data(),&error);
        if(handle){api.close_event(api.user);return;}
        ++attempts;
        const char16_t* error_text=nullptr;
        if(error){
            std::uint32_t characters;
            std::memcpy(&characters,static_cast<const std::uint8_t*>(error)+0x4c,4);
            if(characters)error_text=reinterpret_cast<const char16_t*>(static_cast<const std::uint8_t*>(error)+0x50);
        }
        const auto* pattern=(error_text?labels::initialization_detail:labels::initialization_generic)[language];
        std::vector<char16_t> formatted(3072+(error_text?std::char_traits<char16_t>::length(error_text):0));
        const std::uint64_t values[]={attempts,reinterpret_cast<std::uintptr_t>(error_text)};
        text::format(formatted.data(),pattern,values);
        if(error){api.release_error(api.user,error);error=nullptr;}
        api.retry(api.user,formatted.data());
        api.wait(api.user);
    }
}
std::atomic<Owner*> Owner::active_{nullptr};
Owner::Owner(memory::Handle& handle,const std::uint32_t& language,std::uint8_t& close_requested,
             messages::View messages,const messages::Api& api) noexcept
    :handle_(handle),language_(language),close_requested_(close_requested),messages_(messages),message_api_(api){}
void Owner::retry(){if(retry_event_)SetEvent(retry_event_);}
void Owner::cancel(){close_requested_=1;}
void Owner::accept(){active_.load(std::memory_order_acquire)->retry();}
void Owner::reject(){active_.load(std::memory_order_acquire)->cancel();}
void Owner::initialize_device(const std::string& directory){
    Arguments arguments(directory,GetFileAttributesA((directory+"\\mmap.txt").c_str())!=INVALID_FILE_ATTRIBUTES);
    retry_event_=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    active_.store(this,std::memory_order_release);
    const InitializationApi api{this,
        [](void*,std::uint32_t n,const char*const* values,void** error){
            return vmm_runtime::exports().get<vmm_runtime::InitializeEx>(vmm_runtime::Export::VMMDLL_InitializeEx)(n,values,error);
        },
        [](void*,void* error){LocalFree(error);},
        [](void* context,const char16_t* text){
            auto& owner=*static_cast<Owner*>(context);
            messages::confirm(owner.messages_,owner.message_api_,5,accept,reject,1,text,nullptr);
        },
        [](void* context){WaitForSingleObject(static_cast<Owner*>(context)->retry_event_,INFINITE);},
        [](void* context){CloseHandle(static_cast<Owner*>(context)->retry_event_);}};
    vmm_startup::initialize(handle_,language_,arguments,api);
}
}
