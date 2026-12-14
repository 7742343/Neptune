#include "startup_services.hpp"
#include "target_wait_text.hpp"
#include "../business_owner/refresh_text.hpp"
#include <bit>

namespace neptune::application {
namespace {std::uint64_t pointer(const void* p){return reinterpret_cast<std::uintptr_t>(p);}}
void* StartupServices::allocate(void* user,std::uint32_t bytes){
    const auto memory=static_cast<StartupServices*>(user)->platform_.services().memory;
    return memory.allocate(memory.user,bytes);
}
void StartupServices::release(void* user,void* data){
    const auto memory=static_cast<StartupServices*>(user)->platform_.services().memory;
    memory.release(memory.user,data);
}
void StartupServices::sampling_notice(void* user,vmm_sampling::Notice kind,std::uint32_t first,std::uint32_t second){
    const std::uint64_t args[]={first,kind==vmm_sampling::Notice::vmm_map
        ?pointer(second?vmm_sampling::refreshed_suffix():""):second};
    static_cast<StartupServices*>(user)->platform_.diagnostics().emit(vmm_sampling::notice_format(kind),args);
}
void StartupServices::optimization_notice(void* user,vmm_optimization::Notice kind,double first,std::uint32_t second){
    const std::uint64_t args[]={kind==vmm_optimization::Notice::sample_short
        ?static_cast<std::uint32_t>(first):std::bit_cast<std::uint64_t>(first),second};
    static_cast<StartupServices*>(user)->platform_.diagnostics().emit(vmm_optimization::notice_format(kind),args);
}
void StartupServices::refresh_failure(void* user,std::uint64_t option){
    auto& self=*static_cast<StartupServices*>(user);const auto native=self.platform_.services();
    notifications::push(self.application_.notification_view(),native.notices,
        business_owner::detail::refresh_text[self.application_.settings.language_id],&option);
}
// Retain unknown-layout diagnostic fields locally. No server-upload consumer
// is installed, and no successful discovery is inferred from these messages.
void StartupServices::keyboard(void* user,const char* module,std::uint32_t stamp,std::uint32_t offset,bool relative,std::int32_t build){
    const std::uint64_t args[]={pointer(module),stamp,offset,relative,std::uint32_t(build)};
    static_cast<StartupServices*>(user)->platform_.diagnostics().emit(
        "keyboard module=%s timestamp=%08X offset=%08X relative=%u build=%d",args);
}
void StartupServices::cursor(void* user,const char* module,std::uint32_t stamp,std::uint32_t offset,bool relative,bool indirect,std::int32_t build){
    const std::uint64_t args[]={pointer(module),stamp,offset,relative,indirect,std::uint32_t(build)};
    static_cast<StartupServices*>(user)->platform_.diagnostics().emit(
        "cursor module=%s timestamp=%08X offset=%08X relative=%u indirect=%u build=%d",args);
}
void StartupServices::display(void* user,const char* module,std::uint32_t stamp,std::uint32_t offset,bool relative,bool indirect,std::int32_t build){
    const std::uint64_t args[]={pointer(module),stamp,offset,relative,indirect,std::uint32_t(build)};
    static_cast<StartupServices*>(user)->platform_.diagnostics().emit(
        "display module=%s timestamp=%08X offset=%08X relative=%u indirect=%u build=%d",args);
}
vmm_discovery::InitializationEnvironment StartupServices::discovery_environment(){
    vmm_discovery::InitializationEnvironment env{};
    env.discovery.context=this;env.discovery.allocate=allocate;env.discovery.release=release;
    env.discovery.log_preset=keyboard;env.discovery.registry=platform_.services().registry;
    env.log_cursor=cursor;env.log_display=display;
    env.refresh={application_.vmm,nullptr,this,refresh_failure};
    return env; // Owner::discover_system binds only the checked original exports.
}
std::uint32_t StartupServices::optimize(){return application_.optimize_device(this,sampling_notice,optimization_notice);}
void StartupServices::target_search(){platform_.publish_status(target_text::search,nullptr);}
void StartupServices::target_image_wait(std::int32_t result,std::uint64_t target_system_time){
    const auto& target=application_.target;
    const std::uint64_t args[]={pointer("TslGame.exe"),target.working_set>>20,
        (target_system_time-target.creation_time)/10000000u,static_cast<std::uint32_t>(result)};
    platform_.publish_status(target_text::image_wait,args);
}
}
