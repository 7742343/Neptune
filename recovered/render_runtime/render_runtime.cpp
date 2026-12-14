#include "render_runtime.hpp"
#include "../ui_menu/config_binding.hpp"
#include "../ui_interaction/palette.hpp"
#include "../local_validation/local_validation.hpp"
#include "../render_selection/original_data.hpp"
#include "../text_geometry/notification_binding.hpp"
#include <algorithm>
#include <cstring>
#include <exception>
#include <string>
#include <intrin.h>
#include <imm.h>
#include <xmmintrin.h>

namespace neptune::render_runtime {
namespace {
std::int64_t signed_bits(std::uint64_t bits){std::int64_t out;std::memcpy(&out,&bits,8);return out;}
std::int32_t signed_bits(std::uint32_t bits){std::int32_t out;std::memcpy(&out,&bits,4);return out;}
template<class T>void* bounded(T& object,std::size_t width) noexcept{return width<=sizeof(object)?static_cast<void*>(&object):nullptr;}
// These reads cross the original render/producer-thread boundary. Keep the
// actual original bytes and Windows interlocked semantics, not cached copies.
std::uint8_t load_byte(std::uint8_t& byte){return static_cast<std::uint8_t>(_InterlockedCompareExchange8(reinterpret_cast<volatile char*>(&byte),0,0));}
std::int64_t load_clock(std::int64_t& value){return InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(&value),0,0);}
std::uint64_t sequence_value(std::atomic<std::uint64_t>& value){std::uint64_t expected=0;value.compare_exchange_strong(expected,0,std::memory_order_seq_cst);return expected;}
}
void persist_preset_keys(config::Controller& c,std::uint16_t& previous_items,const config::ControllerEnvironment& environment){
    const auto write=[&](const char* name,const void* data,std::uint32_t size){environment.tables.write_registry(environment.tables.context,name,data,size);};
    if(c.ar.previous_cycle_key!=c.ar.cycle_key){c.ar.previous_cycle_key=c.ar.cycle_key;write("pubg_ar_preset_key",&c.ar.cycle_key,2);}
    if(std::memcmp(c.previous_ar_keys.data(),c.ar_keys.data(),6)){c.previous_ar_keys=c.ar_keys;write("pubg_ar_preset_keys",c.ar_keys.data(),6);}
    if(c.previous_ar_key_count!=c.ar_key_count){c.previous_ar_key_count=c.ar_key_count;write("pubg_ar_preset_keyscount",&c.ar_key_count,2);}
    if(c.items.previous_cycle_key!=c.items.cycle_key){c.items.previous_cycle_key=c.items.cycle_key;write("pubg_it_preset_key",&c.items.cycle_key,2);}
    if(std::memcmp(c.previous_item_keys.data(),c.item_keys.data(),8)){c.previous_item_keys=c.item_keys;write("pubg_it_preset_keys",c.item_keys.data(),8);}
    if(previous_items!=c.item_key_count){previous_items=c.item_key_count;write("pubg_it_preset_keyscount",&c.item_key_count,2);}
}
void release_captured_keys(ui::interaction::Runtime& state,ui::interaction::Keys& keys){
    if(state.local_last_key&&!ui::interaction::local_key(keys,state.local_last_key))state.local_last_key=0;
    if(state.remote_last_key&&!ui::interaction::remote_key(keys,state.remote_last_key))state.remote_last_key=0;
}
void apply_mode_constraints(config::Storage& configuration,const Shared& shared,render_options::State& options){
    if(!shared.mode_available)*configuration.at(0x2a61aa)=0;
    if(!(shared.target_mode&0xfdu)){
        std::int16_t value;std::memcpy(&value,configuration.at(0x2a61a6),2);
        if(value<800)configuration.put<2>(0x2a61a6,800);
    }else{
        configuration.put<2>(0x2a61a6,0);*configuration.at(0x2a61aa)=0;
        shared.field_287685=0;shared.field_287686=0;
    }
    *configuration.at(0x2a619a)=shared.target_mode!=1;
    if(!*configuration.at(0x2a619a)){*configuration.at(0x2a6160)=0;*configuration.at(0x2a615a)=0;}
    if(shared.optimization_blocker)render_options::set_optimization(options,0);
}

thread_local Runtime* Runtime::current_=nullptr;
Runtime::Runtime(Owners owners,Shared shared,const Environment& environment)
    :owners_(owners),shared_(shared),environment_(environment),
     worker_{owners.timing,owners.producer_state.enabled,owners.producer_state.extra,this,producer_inputs,
         producer::windows_system(this,clock,produce)}{}
producer::Inputs sample_producer_inputs(const Owners& owners)noexcept{
    return {load_byte(owners.settings.producer_mode),owners.session.pacing.active.load(std::memory_order_seq_cst),
        load_byte(owners.settings.mode),load_clock(owners.session.clock.now)};
}
producer::Inputs Runtime::producer_inputs(void* context){
    return sample_producer_inputs(static_cast<Runtime*>(context)->owners_);
}
std::int64_t Runtime::clock(void* context){auto& r=*static_cast<Runtime*>(context);const auto& api=r.environment_.counter;return neptune::frame::performance_ticks(api.query(api.user),r.owners_.session.clock.divisor);}
void Runtime::produce(void* context){auto& r=*static_cast<Runtime*>(context);r.environment_.business.produce54a28(r.environment_.business.user);}
peripheral_reads::Buffers Runtime::key_buffers() noexcept{
    static_assert(offsetof(ui::interaction::Keys,stable)==192);
    static_assert(offsetof(ui::interaction::Keys,user)==256);
    return {reinterpret_cast<std::uint8_t*>(&owners_.keys),owners_.peripheral.buffers.data()+192};
}
messages::View Runtime::message_state() noexcept{return {owners_.message_head,owners_.interaction.capture.block_controls,owners_.interaction.close_requested};}
notifications::View Runtime::notification_state() noexcept{
    auto& s=owners_.notices;
    // Corresponding signed/unsigned integer lvalues may alias in C++. This is
    // the one actual FrameClock::now object, not a separately updated timestamp.
    return {s.lock,s.next,s.allocated,s.entries,reinterpret_cast<const std::uint64_t&>(owners_.session.clock.now),owners_.settings.popup_notifications};
}
hotkeys::View Runtime::hotkey_state() noexcept{
    return {hotkeys_.menu_rebinding,hotkeys_.exit_rebinding,hotkeys_.menu_held,owners_.interaction.shown,
        owners_.interaction.close_requested,shared_.escape_blocked,hotkeys_.exit_released_at,
        hotkeys_.menu_hold_started,hotkeys_.exit_hold_started,hotkeys_.escape_hold_started};
}
void Runtime::notice(const char16_t* format,const std::uint64_t* arguments){notifications::push(notification_state(),environment_.notification_memory,format,arguments);}
void Runtime::post(std::uint8_t kind,const char16_t* format,const std::uint64_t* arguments){messages::post(message_state(),environment_.message_api,kind,format,arguments);}
void Runtime::toast(void* context,const char16_t* text,const std::uint64_t* arguments){static_cast<Runtime*>(context)->notice(text,arguments);}
void Runtime::popup(void* context,std::uint32_t kind,const char16_t* text,const std::uint64_t* arguments){static_cast<Runtime*>(context)->post(static_cast<std::uint8_t>(kind),text,arguments);}
void Runtime::peripheral_notice(void* context,const char16_t* text,std::uint32_t argument){
    const std::uint64_t value=argument;static_cast<Runtime*>(context)->notice(text,&value);
}
void Runtime::peripheral_shutdown(void* context){static_cast<Runtime*>(context)->owners_.shutdown.begin();}
bool Runtime::write_setting(void* context,const char* name,const void* data,std::uint32_t size){auto& api=static_cast<Runtime*>(context)->environment_.configuration.tables;return api.write_registry(api.context,name,data,size);}
void* Runtime::resolve(void* context,std::uint32_t rva,std::size_t width){return static_cast<Runtime*>(context)->menu_field(rva,width);}
void* Runtime::menu_field(std::uint32_t rva,std::size_t width){
    if(auto* p=ui::menu::configuration_field(owners_.configuration,rva,width))return p;
    if(auto* p=settings::menu_field(owners_.settings,rva,width))return p;
    if(auto* p=render_options::menu_field(owners_.options,rva,width))return p;
    if(auto* p=render_session::menu_field(owners_.session,rva,width))return p;
    switch(rva){
    case 0x28dc92:return bounded(owners_.device.status.connected,width);
    case 0x28e230:return bounded(owners_.connection.fields.ip,width);
    case 0x28e250:return bounded(owners_.connection.fields.port,width);
    case 0x28e25c:return bounded(owners_.connection.fields.uuid,width);
    case 0x28e270:return bounded(owners_.device.status.displayed,width);
    case 0x28eff1:return bounded(shared_.mode_available,width);
    case 0x2e8208:return bounded(owners_.language_names,width);
    default:return environment_.business.additional_fields.resolve(environment_.business.additional_fields.user,rva,width);
    }
}
config::Inputs Runtime::reset_inputs() const noexcept{
    const auto& m=owners_.session.metrics;
    return {m.height_scale,m.font_sizes[1],m.font_sizes[3],nullptr,
        [](void*,std::int32_t index){return ui::interaction::palette[index];}};
}
void Runtime::reset_esp(){config::reset_esp(current_->owners_.configuration.storage,current_->reset_inputs());}
void Runtime::reset_ar(){config::reset_ar(current_->owners_.configuration.storage,current_->reset_inputs());}
void Runtime::reset_items(){config::reset_items(current_->owners_.configuration.storage,current_->reset_inputs());}
void Runtime::reset_advanced(){config::reset_advanced(current_->owners_.configuration.storage,current_->reset_inputs());}
void Runtime::load_presets(){auto& r=*current_;config::load_presets(r.owners_.configuration,r.owners_.settings.language_id,r.environment_.configuration);}
void Runtime::import_presets(){auto& r=*current_;config::import_presets(r.owners_.configuration,r.owners_.settings.language_id,r.environment_.configuration);}
void Runtime::export_presets(){auto& r=*current_;config::export_presets(r.owners_.configuration,r.owners_.settings.language_id,r.environment_.configuration);}
void Runtime::device_connect(){auto& r=*current_;devices::request_connection(r.owners_.device,r.owners_.connection,r.environment_.devices,r.environment_.connection);}
void Runtime::device_test_move(){auto& r=*current_;devices::request_movement_test(r.owners_.device,r.environment_.devices);}
void Runtime::sharing_toggle(){
    auto& business=current_->environment_.business;
    business.sharing_toggle(business.additional_fields.user);
}
LRESULT CALLBACK Runtime::window_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam){
    auto& r=*current_;
    return neptune::frame::window_message(neptune::frame::WindowView{r.owners_.interaction.close_requested,r.owners_.settings.force_rebuild},
        neptune::frame::windows_messages(),reinterpret_cast<std::uintptr_t>(window),message,wparam,lparam);
}
ui::frame::Settings Runtime::ui_settings() const noexcept{
    ui::frame::PointI pointer;std::memcpy(&pointer,&owners_.peripheral.pointer_result[0],8);
    const auto& s=owners_.session;const auto& o=owners_.options;
    return {pointer,{s.scale.x,s.scale.y},{s.scale.display_rectangle.left,s.scale.display_rectangle.top},
        o.topmost,o.transparent,owners_.device.status.testing,0};
}
void Runtime::rebuild(){
    auto& s=owners_.session;auto& menu=owners_.menu;auto& interaction=owners_.interaction;
    // This owner is the sole render thread; all original static callbacks are
    // dispatched on that thread. Device/producer worker contexts remain explicit.
    current_=this;
    s.window.procedure=window_proc;
    menu.bindings={this,resolve};
    menu.actions={reset_esp,reset_ar,reset_items,reset_advanced,load_presets,import_presets,export_presets,
        device_connect,device_test_move,sharing_toggle};
    menu.validators={local_validation::resolution,local_validation::ipv4,local_validation::port,local_validation::uuid,local_validation::endpoint};
    interaction.native_window=owners_.settings.popup_notifications!=0;
    if(interaction.native_window)owners_.peripheral.pointer_result[0]=0;
    render_session::rebuild(s,menu,owners_.settings,owners_.options,owners_.producer_state,
        owners_.initialization,environment_.resources,environment_.render,interaction,owners_.status);
    const auto& rectangle=s.client_rectangle;
    interaction.viewport[0]=rectangle.left;interaction.viewport[1]=rectangle.top;
    interaction.viewport[2]=rectangle.right;interaction.viewport[3]=rectangle.bottom;
    owners_.peripheral.frame_interval=s.selection.frame_interval;
    hotkeys_.menu_held=0;hotkeys_.menu_rebinding=0;hotkeys_.exit_rebinding=0;hotkeys_.exit_released_at=0;
}
display::RectangleSource& Runtime::target_source() noexcept{
    auto& resources=environment_.resources;
    return resources.live_rectangle?*resources.live_rectangle:resources.rectangle;
}
void Runtime::produce_frame(){
    auto& session=owners_.session;
    if(!session.pacing.active.load(std::memory_order_seq_cst))return;
    shared_.screen_center_x=session.metrics.half_width;shared_.screen_center_y=session.metrics.half_height;
    auto& producer_state=owners_.producer_state;auto& settings=owners_.settings;
    if(!owners_.options.multi_processor){
        if(settings.producer_mode==2){display::stop(producer_state,environment_.render.threads);settings.producer_mode=1;}
        producer::step(owners_.timing,producer_inputs(this),producer_state.extra,worker_.system);
        return;
    }
    if(settings.producer_mode!=2){
        producer_state.enabled.exchange(1,std::memory_order_seq_cst);
        if(producer_state.has_extra)producer_state.extra=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        worker_.completion_event=producer_state.extra;
        // B2308 is CreateThread plus optional thread-id output. Its null-handle
        // behavior is retained; do not turn creation failure into success.
        DWORD thread_id=0;producer_state.thread=CreateThread(nullptr,0,producer::run,&worker_,0,&thread_id);
        settings.producer_mode=2; // Original publication is AFTER CreateThread.
    }
    if(producer_state.has_extra){environment_.render.threads.wait(producer_state.extra,10);return;}
    std::uint64_t value;
    do{value=sequence_value(owners_.timing.sequence);}while(signed_bits(value)<=signed_bits(last_sequence_));
    // A5750 stores the successful CMPXCHG's RAX, not a second global reload.
    last_sequence_=value;
}
bool Runtime::frame(){
    current_=this;auto& s=owners_.session;auto& interaction=owners_.interaction;
    const auto& window=environment_.render.window;
    MSG message;
    while(window.peek(&message,nullptr,0,0,PM_REMOVE)){
        if(message.message==WM_QUIT){interaction.close_requested=1;break;}
        window.translate(&message);window.dispatch(&message);
    }
    if(interaction.close_requested){
        environment_.render.execution_state(ES_CONTINUOUS);
        owners_.shutdown.begin();
    }
    render_session::begin_frame(s,owners_.menu,environment_.counter);
    if(!s.pacing.active.load(std::memory_order_seq_cst)&&shared_.timing_enabled){
        // The render thread owns language changes; sample its current selection
        // at the original E95E0 call, before this frame's settings update.
        owners_.peripheral_results.language=static_cast<std::int32_t>(owners_.settings.language_id);
        auto refresh=environment_.memory_refresh;
        if(environment_.resources.live_vmm)refresh.vmm=*environment_.resources.live_vmm;
        const peripheral_results::Api api{this,peripheral_notice,peripheral_shutdown,refresh};
        inactive_peripheral::cycle(owners_.peripheral,owners_.peripheral_results,key_buffers(),
            owners_.inactive_scatter,owners_.peripheral_pid,s.clock.now,environment_.memory,api);
    }
    hotkeys::update(owners_.settings,hotkey_state(),owners_.keys,static_cast<std::uint64_t>(s.clock.now),environment_.hotkey_clock);
    const auto input=ui_settings();const auto native_ui=ui::frame::windows_system(s.window.handle);
    if(!owners_.settings.popup_notifications){
    produce_frame();
    resource_core::TextureIndex textures(s.failures,*s.textures);
    draw::RenderContext reader{s.geometry,s.fonts,s.scratch,s.lines,textures,environment_.draw_failures,s.metrics.ui_scale};
    draw::render_latest(owners_.frames.frames,reader);
    if(interaction.shown){
        ui::frame::update(ui::menu::as<ui::Window>(owners_.menu.root),input,owners_.keys,interaction,
            owners_.menu.theme,owners_.menu.drawing,owners_.status,environment_.status_lock,
            ui::overlays::geometry_metrics(s.drawing),ui::interaction::windows_platform(s.window.handle),native_ui);
        const settings::Environment settings_api{this,write_setting,toast,popup,environment_.render.threads};
        if(settings::update(owners_.settings,{hotkeys_.menu_rebinding,hotkeys_.exit_rebinding},owners_.producer_state,
            owners_.mode1_names,owners_.mode2_names,s.memory,settings_api))return true;
    }
    if(interaction.shown){
        const auto& rectangle=s.scale.display_rectangle;
        const auto width=signed_bits(std::uint32_t(rectangle.right)-std::uint32_t(rectangle.left));
        const auto height=signed_bits(std::uint32_t(rectangle.bottom)-std::uint32_t(rectangle.top));
        if(render_options::commit(owners_.options,width,height,{this,write_setting}))return true;
        persist_preset_keys(owners_.configuration,shared_.previous_item_key_count,environment_.configuration);
        config::flush_changes(owners_.configuration,environment_.configuration);
    }
    release_captured_keys(interaction,owners_.keys);
    apply_mode_constraints(owners_.configuration.storage,shared_,owners_.options);
    preset::update(owners_.configuration,preset_latches_,owners_.keys,interaction.local_last_key,
        interaction.remote_last_key,owners_.settings.language_id,environment_.configuration,{this,toast});
    geometry::NotificationBinding notice_geometry{&s.geometry,&s.fonts,&s.scratch};
    notifications::render(notification_state(),environment_.notification_memory,
        {s.metrics.width,s.metrics.font_sizes[1],s.metrics.line_heights[1],owners_.menu.theme.colors[1],owners_.menu.theme.colors[0]},
        geometry::notification_renderer(notice_geometry));
    }else{
        if(s.startup_scale_pending&&shared_.timing_enabled){
            display::update_scale(s.scale,environment_.resources.current_rectangle(),environment_.resources.read,
                {&owners_.initialization,[](void* p,std::uint8_t code,std::uint32_t detail){
                    render_session::report(*static_cast<render_session::Initialization*>(p),code,detail);}});
            s.startup_scale_pending=false;
        }
        if(render_session::finish_local_startup(owners_.initialization,owners_.settings.popup_notifications,
            interaction.capture.block_controls,interaction.shown))return true;
    }
    messages::render(message_state(),environment_.message_api,input,native_ui,owners_.keys,
        owners_.menu.theme,owners_.menu.drawing,static_cast<std::int32_t>(owners_.settings.language_id),shared_.escape_blocked);
    if(!owners_.settings.popup_notifications&&owners_.options.draw_fps){
        const auto value=std::min(signed_bits(s.fps.fps),std::int32_t{9999});
        const auto wide=std::to_wstring(value);const auto* text=reinterpret_cast<const char16_t*>(wide.c_str());
        geometry::text(s.geometry,s.fonts,s.scratch,{4.0f,4.0f},owners_.menu.theme.colors[0],0xff222222u,0,
            s.metrics.font_sizes[2],text,0,0x200);
    }
    s.pacing.timing_enabled=shared_.timing_enabled;s.pacing.fast_flag=owners_.device.status.testing;
    render_tail::WindowsContext native{s.window.handle,s.device.swap_chain,s.device.device,s.device.used_warp,
        s.clock.divisor,this,toast,owners_.settings.language_id};
    const auto result=render_session::end_frame(s,owners_.options,shared_.draw_flag!=0,environment_.counter,
        render_tail::windows_system(native),owners_.settings.popup_notifications!=0);
    if(!result.device_lost)return false;
    render_tail::recover(result.status,render_tail::windows_recovery(native));return true;
}
[[noreturn]] void Runtime::run(){
    current_=this;SetThreadPriority(GetCurrentThread(),1);
    // A4676/A4679 -> F99F3 -> original IMM32!ImmDisableIME terminal.
    ImmDisableIME(0xffffffffu);
    _mm_setcsr(_mm_getcsr()|0x8040u);neptune::frame::initialize_fps(owners_.session.fps);
    for(;;){rebuild();while(!frame()){} }
}
}
