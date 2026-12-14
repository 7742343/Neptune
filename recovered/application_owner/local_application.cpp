#include "local_application.hpp"
#include "target_failure_text.hpp"
#include "../startup_process_word/process_word.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include "../text_format/text_format.hpp"
#include <intrin.h>
#include <stdexcept>
#include <utility>

namespace neptune::application {
LocalApplication::LocalApplication(LocalApplicationFiles files)
    :files_(std::move(files)),device_iv_(make_local_device_iv()),
     globals_{game_type_,draw_,optimization_blocker_,center_x_,center_y_,timing_,escape_,
        previous_item_keys_,rank_blocked_},
     platform_(files_.paths.runtime_directory,files_.paths.executable_basename(),device_iv_,files_.registry),
     business_(std::make_unique<business_owner::Owner>()),
     application_(std::make_unique<Owner>(platform_.services(),business_->application_bindings(globals_),
        files_.paths.runtime_directory)),
     menu_(*application_,business_->sharing.ui_source),
     dispatch_(application_->session.pacing.active),startup_(platform_,*application_){
    platform_.bind(*application_);
}
void LocalApplication::mark(LocalPhase phase){
    const std::uint64_t values[]{static_cast<std::uint32_t>(phase)};
    platform_.diagnostics().emit("local application phase=%u",values);
    phase_.store(phase,std::memory_order_release);
}
bool LocalApplication::retry_prompt_pending(){
    const auto messages=platform_.services().messages;
    messages.enter(messages.user);
    const auto* head=application_->message_head;
    const bool pending=head&&head->accept&&head->cancel;
    messages.leave(messages.user);
    return pending;
}
[[noreturn]] void LocalApplication::terminal(const char16_t* text){
    // No Selection or other C++ guard may span this native thread exit.
    // Process-lifetime owners remain alive for the renderer's close path.
    fail_startup_message(application_->message_view(),platform_.services().messages,text);
}
[[noreturn]] void LocalApplication::startup_error(StartupError error){
    fail_startup(application_->message_view(),platform_.services().messages,
                 application_->settings.language_id,error);
}
[[noreturn]] void LocalApplication::run(){
    auto& app=*application_;
    // Rebuilt process-specific mixing key. The native address/PID arithmetic
    // is preserved, but this build has its OWN destination and stack slot;
    // it does not claim to reproduce an unrelated captured process's word.
    std::uintptr_t stack_slot=0;
    mixing_word_=recovered::startup_process_word_inferred(
        reinterpret_cast<std::uintptr_t>(&mixing_word_),__readgsqword(0x30),
        reinterpret_cast<std::uintptr_t>(&stack_slot)+0x50u,GetCurrentProcessId());
    mark(LocalPhase::resources);
    const auto vmm=vmm_runtime::load_original(files_.vmm_directory.c_str());
    if(!vmm.ready)throw std::runtime_error("Cannot load VMM/LeechCore: "+
        std::to_string(vmm.validation_error?vmm.validation_error:vmm.library_error));
    resources_=std::make_unique<Resources>(files_.package,platform_);
    if(app.initialize_local(resources_->font())!=startup_local::FontStatus::ready)
        throw std::runtime_error("Local font initialization failed");
    app.initialize_auxiliaries(previous_game_type_);
    render_runtime::Environment environment{};
    platform_.bind_render_environment(environment);resources_->bind(environment.resources);
    menu_.bind(environment.business);dispatch_.bind(environment.business);
    auto& renderer=app.construct_renderer(environment);
    mark(LocalPhase::renderer);
    if(app.start_renderer_and_wait()!=WAIT_OBJECT_0||app.initialization.status!=1)
        throw std::runtime_error("Renderer startup did not complete");
    mark(LocalPhase::device_wait);
    app.device_startup().initialize_device(files_.paths.runtime_directory);
    mark(LocalPhase::optimization);
    const auto transfer_mode=startup_.optimize();
    const std::uint64_t optimization_arguments[]{transfer_mode};
    platform_.diagnostics().emit("original device benchmark result=%u",optimization_arguments);
    // E920C ConfigSet already commits its0/1 result. This is NOT5E8EE0,
    // NOT5E8EE4, and return2 is not a ready or success value.
    mark(LocalPhase::system_discovery);
    unsigned failures=0;
    for(;;){
        const auto result=app.discover_system(renderer.target_source(),files_.paths.executable_basename(),
            mixing_word_,startup_.discovery_environment());
        if(!result)break;
        if(result==-4)startup_error(StartupError::same_device);
        if(++failures>=120)startup_error(StartupError::kernel_failed);
        const std::uint64_t arguments[]{static_cast<std::uint32_t>(result),failures};
        platform_.diagnostics().emit("kernel environment result=%d attempt=%u",arguments);Sleep(1000);
    }
    mark(LocalPhase::kernel_layout);
    const auto layout=app.discover_process_fields(mixing_word_);
    if(layout!=vmm_discovery::LayoutStatus::ok)
        terminal(u"This kernel identity is not available in the local process-layout table.");
    if(!embree_runtime::load_original(files_.embree_directory.c_str()))
        startup_error(StartupError::embree_failed);
    mark(LocalPhase::local_storage);
    if(app.initialize_business_and_wait()!=WAIT_OBJECT_0)
        throw std::runtime_error("Local business startup event wait failed");
    target_loop();
}
[[noreturn]] void LocalApplication::target_loop(){
    auto& app=*application_;
    for(;;){
        if(const auto* error=prepare_target())terminal(error);
        if(WaitForSingleObject(app.initialization.event,INFINITE)!=WAIT_OBJECT_0)
            throw std::runtime_error("Target cleanup event wait failed");
    }
}
const char16_t* LocalApplication::prepare_target(){
    auto& app=*application_;
    // Cleanup signals before the old callback's sharing reset. Hold
    // the guard through retirement, discovery, binding AND activation.
    auto selection=dispatch_.quiesce();
    if(target_){target_->retire();selection.select(nullptr);target_.reset();}
    mark(LocalPhase::target_search);
    startup_.target_search();
    for(;;){
        const auto result=app.select_target_once(mixing_word_,&startup_,StartupServices::refresh_failure);
        if(result==vmm_discovery::TargetSelectionStatus::unavailable)
            return u"Target discovery has no validated local kernel binding.";
        if(result==vmm_discovery::TargetSelectionStatus::found){
            const auto target_time=vmm_discovery::read_system_time(
                {app.vmm,app.peripheral_pid,vmm_runtime::exports().get<vmm_discovery::Read>(
                    vmm_runtime::Export::VMMDLL_MemReadEx)});
            const auto image=app.discover_target_image();
            if(!image)break;
            startup_.target_image_wait(image,target_time);
        }else startup_.target_search();
        // Original45A8 failure returns to493B just like no candidate.
        // No TargetSession/workers exist yet, and active remains0.
        Sleep(500);
    }
    mark(LocalPhase::target_prepare);
    target_=std::make_unique<business_owner::TargetSession>(platform_,app,*business_,globals_,
        files_.paths);
    selection.select(&target_->producer());
    const std::uint64_t selected_values[]{app.target.pid,app.target.eprocess,app.target.image_base,
        app.target.creation_time,app.target.working_set,app.target.flags,app.image.state.timestamp,
        app.system_discovery.shared.build,app.peripheral_pid,app.process_layout.create_time,
        app.process_layout.section_base,app.process_layout.eprocess_size};
    platform_.diagnostics().emit("target156 selected pid=%u eprocess=%llX base=%llX created=%llX working_set=%llu flags=%08X timestamp=%08X ntbuild=%u kernel_pid=%u create_offset=%X base_offset=%X process_size=%X",selected_values);
    const auto prepared=target_->start();
    if(!prepared){
        const auto& decoder=target_->decoder();const auto error=decoder.status();
        const std::uint64_t arguments[]{static_cast<std::uint32_t>(prepared.stage),
            static_cast<std::uint32_t>(prepared.names.error),prepared.names.address,
            static_cast<std::uint32_t>(error.error),error.offset};
        platform_.diagnostics().emit("target preparation stage=%u names=%u address=%llX decoder=%u decoder_offset=%llX",arguments);
        const auto io=decoder.observation();
        const std::uint64_t io_values[]{io.api,io.pid,io.address,io.requested,io.received,static_cast<std::uint32_t>(io.result)};
        platform_.diagnostics().emit("target156 reader api=%u pid=%u address=%llX requested=%llu received=%llu result=%d",io_values);
        const auto& identity=decoder.image_identity();
        std::array<char,65> hash{};constexpr char hex[]="0123456789abcdef";
        for(std::size_t i=0;i<identity.headers_sha256.size();++i){hash[i*2]=hex[identity.headers_sha256[i]>>4];hash[i*2+1]=hex[identity.headers_sha256[i]&15];}
        const std::uint64_t image_values[]{decoder.has_image_identity(),identity.base,identity.size,identity.timestamp,reinterpret_cast<std::uintptr_t>(hash.data())};
        platform_.diagnostics().emit("target156 image valid=%u base=%llX size=%u timestamp=%08X header_sha256=%s",image_values);
        // Original6A9AE publishes2A75C0, kind1 error, then exits only
        // this startup thread. Return first so Selection unlocks.
        // Partial geometry owners are neither destroyed nor retried.
        if(prepared.stage==business_owner::TargetStage::geometry_failed){
            business_->hotkeys.last_message=target_text::geometry_failed[app.settings.language_id];
            return business_->hotkeys.last_message;
        }
        // These are local replacement prerequisites, not the removed
        // original498AB account-verification error.
        return u"Local target preparation failed. No target was activated.";
    }
    mark(LocalPhase::active);
    return nullptr;
}
}
