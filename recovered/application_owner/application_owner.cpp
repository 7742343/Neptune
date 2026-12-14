#include "application_owner.hpp"
#include "../startup_local/radar_settings.hpp"
#include "startup_notices.hpp"
#include <stdexcept>
#include <utility>

namespace neptune::application {
Owner::Owner(const Services& services,BusinessOwners business,std::string directory)
    :services_(services),business_(business),directory_(std::move(directory)),
     session(services.memory,services.failures),
     timing(business.reads.time.fast_ticks,business.reads.time.milliseconds,business.reads.time.frame_interval,timing_counters),
     mode1_names(business.mode1_names),
     keys(ui::interaction::windows_keys()),
     image(vmm,target),
     shutdown_flags(services.shutdown_flags?*services.shutdown_flags:owned_shutdown_flags_),
     shutdown(shutdown_flags),
     store_{services.files,services.registry,directory_,this,notify},
     configuration_api_(config::make_local_environment(store_)),
     devices_({settings.language_id,settings.popup_notifications,services.device_iv,
        services.ticks_per_ms,services.host,services.processes,{this,read,write,erase},this,toast,message}),
     radar_runtime_(radar,session.pacing.active,this,write),radar_reads_(radar,business.reads),
     vmm_startup_(vmm,settings.language_id,interaction.close_requested,message_view(),services.messages){
    configuration.storage.sharing_source=business.sharing_configuration;
    peripheral.canonical_mode=&session.pacing.active;
    peripheral.canonical_force=&devices_.state().status.testing;
    peripheral.canonical_layout=&settings.producer_mode;
    peripheral.canonical_read_flag4=&interaction.shown;
    peripheral.canonical_read_flagf0=&settings.popup_notifications;
    peripheral.canonical_read_flag00=&interaction.capture.block_controls;
    peripheral.canonical_query_base=&target.eprocess;
    peripheral.canonical_query_offset=&system_discovery.offsets.fields[3];
    peripheral_results.canonical_stable_query=&target.flags;
    // The local product removes authorization/heartbeat, including its
    // 28F078 progress lease. Actual read lengths and target flags still apply.
    peripheral_results.require_remote_progress=false;
}

Owner::~Owner(){if(startup_event_owned_)CloseHandle(initialization.event);}
void Owner::create_startup_event(){
    if(initialization.event)throw std::logic_error("startup event already has an owner");
    initialization.status=0;
    initialization.event=CreateEventA(nullptr,FALSE,FALSE,nullptr);
    if(!initialization.event){services_.memory.fail_fast(services_.memory.user,"startup event creation failed");std::terminate();}
    startup_event_owned_=true;
    settings.popup_notifications=1;
    initialization.local_ready.store(0,std::memory_order_seq_cst);
}
std::uint32_t Owner::initialize_business_and_wait(){
    if(!initialization.event)throw std::logic_error("shared startup event required");
    business_.local.initialize({services_.memory.user,services_.memory.allocate,services_.memory.release});
    const auto marks=business_.local.load_marks(services_.registry);
    if(marks!=ERROR_SUCCESS)throw std::runtime_error("Cannot restore local account marks: "+std::to_string(marks));
    initialization.local_ready.store(1,std::memory_order_seq_cst);
    return WaitForSingleObject(initialization.event,INFINITE);
}

messages::View Owner::message_view() noexcept{return {message_head,interaction.capture.block_controls,interaction.close_requested};}
notifications::View Owner::notification_view() noexcept{
    return {notices.lock,notices.next,notices.allocated,notices.entries,
        reinterpret_cast<const std::uint64_t&>(session.clock.now),settings.popup_notifications};
}
render_runtime::Owners Owner::render_owners() noexcept{
    return {session,initialization,menu,settings,options,configuration,producer,timing,frames,
        mode1_names,mode2_names,notices,keys,interaction,status,peripheral,devices_.state(),
        devices_.settings(),peripheral_results,inactive_scatter,peripheral_pid,shutdown,
        language_names,message_head};
}
bool Owner::read(void* p,const char* name,void* data,std::uint32_t size,bool exact){
    auto& registry=static_cast<Owner*>(p)->services_.registry;
    return recovered::read_binary_setting_inferred(registry,recovered::RegistryArea::neptune,name,data,size,exact);
}
bool Owner::write(void* p,const char* name,const void* data,std::uint32_t size){
    auto& registry=static_cast<Owner*>(p)->services_.registry;
    return recovered::write_binary_setting_inferred(registry,recovered::RegistryArea::neptune,name,data,size);
}
bool Owner::erase(void* p,const char* name){
    auto& registry=static_cast<Owner*>(p)->services_.registry;
    return registry.delete_value(registry.context,recovered::RegistryArea::neptune,name)==ERROR_SUCCESS;
}
void Owner::toast(void* p,const char16_t* text,const std::uint64_t* values,std::uint32_t){
    auto& owner=*static_cast<Owner*>(p);
    notifications::push(owner.notification_view(),owner.services_.notices,text,values);
}
void Owner::message(void* p,std::uint8_t kind,const char16_t* text){
    auto& owner=*static_cast<Owner*>(p);
    messages::post(owner.message_view(),owner.services_.messages,kind,text,nullptr);
}
void Owner::notify(void* p,const char16_t* text){toast(p,text,nullptr,0);}
startup_local::FontStatus Owner::initialize_local(startup_core::ByteView packaged_font){
    startup_local::initialize_choices(settings,language_names,
        startup_local::query_preferred_language(startup_local::windows_language_api()));
    startup_local::load_choices(settings,services_.registry);
    const auto result=startup_local::load_font(font,settings,language_names,directory_,
        services_.files,startup_local::windows_font_system(),packaged_font);
    if(result!=startup_local::FontStatus::ready)return result;
    create_startup_event();
    startup_local::load_render_options(options,settings.producer_mode,services_.registry);
    return result;
}
std::uint32_t Owner::optimize_device(void* notice_user,
    void(*sampling_notice)(void*,vmm_sampling::Notice,std::uint32_t,std::uint32_t),
    void(*optimization_notice)(void*,vmm_optimization::Notice,double,std::uint32_t)){
    if(!vmm||!vmm_runtime::ready())throw std::logic_error("original VMM exports and live handle required");
    vmm_optimization::Bindings bindings{session.clock.palette.random_seed,session.clock.divisor,
        vmm_sampling::bind(notice_user,sampling_notice),notice_user,optimization_notice};
    // bind's user pointer references this stack object only through the
    // synchronous optimize call. RNG, divisor, speed and handle are canonical.
    return vmm_optimization::optimize(vmm,vmm_speed,vmm_optimization::bind(bindings));
}
void Owner::initialize_auxiliaries(std::uint8_t& previous_game_type){
    if(!initialization.event||font.bytes.empty()||renderer_)
        throw std::logic_error("auxiliary startup requires completed local setup and no render worker");
    config::register_tables(configuration.tables,configuration.storage,configuration_api_.tables);
    config::initialize_selection(configuration.ar,configuration.items,configuration.ar_keys,
        configuration.item_keys,configuration.ar_key_count,configuration.item_key_count);
    if(business_.render.field_287685)toast(this,startup_text::enlarge[settings.language_id],nullptr,0);
    if(business_.render.field_287686)toast(this,startup_text::shrink[settings.language_id],nullptr,0);
    devices_.connect();
    radar_runtime_.initialize();
    startup_local::restore_radar_settings(radar,services_.registry);
    radar_runtime_.auto_connect();
    if(!read(this,"game_type",&previous_game_type,1,true))previous_game_type=0;
}
vmm_discovery::InitializationView Owner::discovery_view(display::RectangleSource& rectangle,
    const char* basename,const std::uint32_t& mixing_word) noexcept{
    return {vmm,peripheral_pid,business_.render.timing_enabled,mixing_word,
        peripheral.source,peripheral.pointer_source,rectangle,inactive_scatter,
        session.scale.target_rectangle,basename};
}
std::int32_t Owner::discover_system(display::RectangleSource& rectangle,const char* basename,
    const std::uint32_t& mixing_word,
    vmm_discovery::InitializationEnvironment environment){
    if(!vmm||!vmm_discovery::bind_original_runtime(environment,render_options::optimization_value(options)))
        throw std::logic_error("original VMM exports and live handle required");
    render_options::bind_optimization(environment.scatter,options);
    environment.discovery.registry=services_.registry;
    return vmm_discovery::initialize(discovery_view(rectangle,basename,mixing_word),system_discovery,environment);
}
render_runtime::Runtime& Owner::construct_renderer(render_runtime::Environment environment){
    if(renderer_)throw std::logic_error("renderer owner already constructed");
    if(!vmm_runtime::ready() || (!settings.popup_notifications&&!vmm))
        throw std::logic_error("original VMM exports required; business mode also requires live handle");
    if(font.bytes.empty() || !initialization.event || !initialization.fatal)
        throw std::logic_error("actual startup font and render initialization required");
    if(!environment.business.produce54a28 || !environment.business.additional_fields.resolve || !environment.business.sharing_toggle)
        throw std::logic_error("real business producer and menu callbacks required");
    if(!vmm_runtime::bind_memory(environment.memory,render_options::optimization_value(options)))
        throw std::logic_error("original VMM scatter exports unavailable");
    render_options::bind_optimization(environment.memory,options);
    environment.resources.font={font.bytes.data(),font.bytes.size()};
    environment.resources.read=vmm_runtime::mem_read_ex();
    environment.resources.rectangle.handle=reinterpret_cast<void*>(vmm);
    environment.resources.live_vmm=&vmm;
    environment.resources.startup_monitor={this,read,GetCursorPos};
    environment.configuration=configuration_api_;
    environment.notification_memory=services_.notices;
    environment.message_api=services_.messages;
    environment.devices=devices_.environment();
    environment.connection=devices_.connection_environment();
    environment.memory_refresh.vmm=vmm;
    environment.memory_refresh.config_set=vmm_runtime::exports().get<vmm_runtime::ConfigSet>(vmm_runtime::Export::VMMDLL_ConfigSet);
    renderer_.emplace(render_owners(),business_.render,environment);
    return *renderer_;
}
std::uint32_t Owner::start_renderer_and_wait(){
    if(!renderer_||!initialization.event)throw std::logic_error("constructed renderer and shared startup event required");
    const auto thread=CreateThread(nullptr,0,[](void* p)->DWORD{
        static_cast<render_runtime::Runtime*>(p)->run();
    },&*renderer_,0,nullptr);
    CloseHandle(thread);
    return WaitForSingleObject(initialization.event,INFINITE);
}
vmm_discovery::LayoutStatus Owner::discover_process_fields(std::uint32_t mixing_word){
    if(!vmm||!vmm_runtime::ready())
        throw std::logic_error("original VMM exports and live handle required");
    const auto& table=vmm_runtime::exports();using E=vmm_runtime::Export;
    vmm_discovery::KeyboardEnvironment environment{};
    environment.memory={vmm,peripheral_pid,table.get<vmm_discovery::Read>(E::VMMDLL_MemReadEx)};
    environment.module=table.get<decltype(environment.module)>(E::VMMDLL_Map_GetModuleFromNameU);
    environment.free_map=table.get<decltype(environment.free_map)>(E::VMMDLL_MemFree);
    const auto status=vmm_discovery::discover_process_layout(environment,kernel_identity,process_layout);
    if(status==vmm_discovery::LayoutStatus::ok)
        process_fields=vmm_discovery::encode_process_fields(process_layout,mixing_word);
    return status;
}
vmm_discovery::TargetSelectionStatus Owner::select_target_once(std::uint32_t mixing_word,
    void* notice_user,void(*refresh_failure)(void*,std::uint64_t)){
    target={};
    if(!vmm||!vmm_runtime::ready()||kernel_identity.pdb_name.empty()||!refresh_failure)
        return vmm_discovery::TargetSelectionStatus::unavailable;
    const auto encoded=vmm_discovery::encode_process_fields(process_layout,mixing_word);
    if(encoded.vm!=process_fields.vm||encoded.working_set_page!=process_fields.working_set_page
        ||encoded.section_base!=process_fields.section_base||encoded.create_time!=process_fields.create_time)
        return vmm_discovery::TargetSelectionStatus::unavailable;
    const auto& exports=vmm_runtime::exports();using E=vmm_runtime::Export;
    return vmm_discovery::select_target_once(target,{
        {vmm,peripheral_pid,exports.get<vmm_discovery::Read>(E::VMMDLL_MemReadEx)},
        system_discovery.offsets,process_fields,mixing_word,system_discovery.system_head,
        exports.get<vmm_discovery::ProcessInformation>(E::VMMDLL_ProcessGetInformation),
        {vmm,exports.get<vmm_runtime::ConfigSet>(E::VMMDLL_ConfigSet),notice_user,refresh_failure}});
}
pointer_transform::TargetView Owner::target_view() const noexcept{
    return {vmm,target.pid,target.eprocess,target.creation_time,target.image_base,peripheral_pid,process_layout};
}
std::int32_t Owner::discover_target_image(){
    if(!vmm_runtime::ready())throw std::logic_error("original VMM exports required");
    return image.inspect(vmm_runtime::exports().get<vmm_discovery::Read>(vmm_runtime::Export::VMMDLL_MemReadEx));
}
}
