#include "application_owner.hpp"
#include "../config_defaults/win32_storage.hpp"
#include "../business_owner/business_owner.hpp"
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <sstream>
#include <algorithm>
#include <vector>

namespace {
[[noreturn]] void fail(std::size_t){ExitProcess(80);}
void* allocate(void*,std::size_t n){auto* p=HeapAlloc(GetProcessHeap(),0,n);if(!p)fail(n);return p;}
void release(void*,void* p){HeapFree(GetProcessHeap(),0,p);}
void memory_fail(void*,const char*){fail(0);}
void* host_allocate(void* p,std::uint32_t n){return allocate(p,n);}
char16_t* text_allocate(void* p,std::size_t n){return static_cast<char16_t*>(allocate(p,n));}
void text_release(void* p,char16_t* text){release(p,text);}
void sleep(void*,std::uint32_t ms){Sleep(ms);}
std::int64_t clock(void*){FILETIME t;GetSystemTimeAsFileTime(&t);std::int64_t n;std::memcpy(&n,&t,8);return n;}
void enter(void* p){EnterCriticalSection(static_cast<CRITICAL_SECTION*>(p));}
void leave(void* p){LeaveCriticalSection(static_cast<CRITICAL_SECTION*>(p));}
class Failures final:public neptune::resource_core::FailurePolicy{
    void fail(const neptune::resource_core::Failure&)override{::fail(0);}
};
DWORD WINAPI initialize_business(void* p){return static_cast<neptune::application::Owner*>(p)->initialize_business_and_wait();}
DWORD WINAPI enqueue_request(void* p){static_cast<neptune::startup_business::Storage*>(p)->enqueue(0x12345678,6);return 0;}
struct PeripheralRequest {
    std::uint64_t address;
    std::uint32_t size;
    void* output;
};
thread_local std::vector<PeripheralRequest>* peripheral_requests=nullptr;
std::int32_t record_peripheral_read(neptune::memory::Handle,std::uint64_t address,
    std::uint32_t size,void* output,std::uint32_t*){
    peripheral_requests->push_back({address,size,output});
    return 0; // Request observation only: no bytes written and no successful DMA.
}
template<class Check>void check_peripheral_bindings(neptune::application::Owner& app,Check check){
    using namespace neptune;
    auto& r=app.peripheral;
    const auto saved_reads=r;
    const auto saved_results=app.peripheral_results;
    const auto saved_active=app.session.pacing.active.load();
    const auto saved_process=app.target.eprocess;
    const auto saved_target_flags=app.target.flags;
    const auto saved_offset=app.system_discovery.offsets.fields[3];
    const std::array<std::uint8_t*,5> flags{&app.interaction.shown,&app.settings.popup_notifications,
        &app.interaction.capture.block_controls,&app.devices().state().status.testing,&app.settings.producer_mode};
    std::array<std::uint8_t,5> saved_flags{};
    for(unsigned i=0;i<flags.size();++i){saved_flags[i]=*flags[i];*flags[i]=0;}
    app.session.pacing.active.store(0);
    r.force=r.mode=r.layout=r.read_flag4=r.read_flagf0=r.read_flag00=r.read_flag05=0;
    r.source=0x12340000;r.pointer_source=0x56780000;r.query_base=0;r.query_offset=0;
    r.frame_interval=6;r.buffer_counter=1;r.query_status=0;r.last_query=0;
    std::vector<PeripheralRequest> requests;peripheral_requests=&requests;
    memory::System memory{};memory.operations[0].prepare_read=record_peripheral_read;
    memory::Scatter scatter{1,0,0};
    const auto run=[&](std::int64_t now){requests.clear();return peripheral_reads::prepare(r,&scatter,now,memory);};
    const auto request=[&](std::size_t index,std::uint64_t address,std::uint32_t size,void* output){
        return requests.size()>index&&requests[index].address==address&&requests[index].size==size&&requests[index].output==output;
    };
    r.last=0;
    check(run(1000)==1&&!r.pointer_scheduled,"hidden menu does not request cursor");
    for(unsigned i=0;i<4;++i){
        *flags[i]=1;r.last=0;
        check(run(1000)==2&&r.pointer_scheduled&&request(1,r.pointer_source,8,&r.pointer_result[0]),
            "each canonical menu/startup/capture/device flag schedules cursor");
        *flags[i]=0;r.last=0;
        check(run(1000)==1&&!r.pointer_scheduled,"cleared canonical flag stops cursor request");
    }
    r.last=1000;
    check(run(1000)==0&&!r.due,"unforced cadence is preserved");
    app.devices().state().status.testing=1;
    check(run(1000)==2&&r.due,"live device test forces equal-timestamp read");
    app.devices().state().status.testing=0;r.force=1;
    check(run(1000)==0&&!r.due,"bound force overrides stale component storage");
    r.force=0;r.read_flag4=1;r.last=0;
    check(run(1000)==1&&!r.pointer_scheduled,"bound menu overrides stale component storage");
    r.read_flag4=0;r.read_flag05=1;r.last=0;
    check(run(1000)==2&&r.pointer_scheduled,"existing frame-tail flag stays effective");
    r.read_flag05=0;app.interaction.shown=1;app.session.pacing.active.store(1);
    app.settings.producer_mode=2;r.last=0;r.last_query=1000;
    check(run(1000)==2&&r.phase==1&&request(0,r.source,64,r.buffers.data()+192)
        &&request(1,r.pointer_source,8,&r.pointer_result[1]),"live mode 2 uses temporary outputs");
    app.settings.producer_mode=0;r.last=0;
    check(run(1000)==2&&r.phase==0&&request(0,r.source,64,r.buffers.data()+64)
        &&request(1,r.pointer_source,8,&r.pointer_result[0]),"changed mode immediately uses normal outputs");
    app.interaction.shown=0;app.target.eprocess=0xffff800012340000ull;
    app.system_discovery.offsets.fields[3]=0x464;r.last=r.last_query=0;
    check(run(30000000)==2&&r.query_scheduled&&request(1,app.target.eprocess+0x464,4,&r.query_result),
        "active query uses selected EPROCESS plus discovered field offset");
    app.target.eprocess=0xffff800056780000ull;app.system_discovery.offsets.fields[3]=0x304;r.last=r.last_query=0;
    check(run(30000000)==2&&request(1,app.target.eprocess+0x304,4,&r.query_result),
        "target reselection and offset changes stay live");
    app.session.pacing.active.store(0);r.last=r.last_query=0;
    check(run(30000000)==1&&!r.query_scheduled,"inactive path never queries target state");
    // E9840 must read the same original 2E81F0 as E963C, at consumption time.
    auto& result=app.peripheral_results;
    check(!result.require_remote_progress,"local owner disables only the removed remote progress lease");
    result.previous_query=result.stable_query=result.progress_snapshot=result.progress_reference=0;
    result.retries=0;result.last_communication=0;result.progress_pending=1;result.progress_count=1199;
    r.due=1;r.buffer_scheduled=r.pointer_scheduled=0;r.query_scheduled=1;
    r.query_status=0;r.query_bytes=4;r.query_result=0x04040001;r.read_flagf0=0;
    r.buffers.fill(0);app.settings.popup_notifications=1;
    peripheral_results::Api results_api{};
    peripheral_results::consume(r,result,30000001,results_api);
    check(result.progress_count==1199&&r.query_result==0x04040001
        &&std::all_of(r.buffers.begin(),r.buffers.begin()+192,[](auto b){return b==0;}),
        "pending startup flag reaches result consumer");
    result.progress_count=1199;r.query_status=0;r.query_result=0x04040001;
    app.settings.popup_notifications=0;r.read_flagf0=1;
    peripheral_results::consume(r,result,30000002,results_api);
    check(result.progress_count==1199&&r.query_result==0x04040001
        &&std::all_of(r.buffers.begin(),r.buffers.begin()+192,[](auto b){return b==0;}),
        "local owner does not require removed authorization-response progress");
    bool local_queries_valid=true;
    for(unsigned i=0;i<1250;++i){
        r.query_bytes=4;r.query_result=0x04040001;
        peripheral_results::consume(r,result,30000010+i,results_api);
        local_queries_valid=local_queries_valid&&r.query_result==0x04040001
            &&std::all_of(r.buffers.begin(),r.buffers.begin()+192,[](auto b){return b==0;});
    }
    check(local_queries_valid&&app.target.flags==0x04040001,
        "valid local queries never synthesize all pressed keys or target exit after the remote progress interval");
    // Target selection and E9840 both publish original 28F070. The stable
    // query must not be an independent, stale copy across target reselection.
    app.settings.popup_notifications=1;app.target.flags=0x04040001;
    r.query_result=0x0604002d;result.previous_query=r.query_result;r.query_status=2;
    peripheral_results::consume(r,result,30000003,results_api);
    check(app.target.flags==r.query_result,"stable query publishes into the selected target flags");
    check(result.stable_query_value()==0x0604002d,"stable query consumer observes publication");
    app.target.flags=0x04040001;result.stable_query=0x0200002c;
    check(result.stable_query_value()==0x04040001,"reselected target replaces stale termination status");
    peripheral_reads::State standalone{};standalone.force=1;standalone.mode=1;standalone.layout=2;
    standalone.source=r.source;standalone.pointer_source=r.pointer_source;standalone.query_base=0x100000;standalone.query_offset=0x44;
    requests.clear();
    check(peripheral_reads::prepare(standalone,&scatter,30000000,memory)==3&&standalone.phase==1
        &&request(2,0x100044,4,&standalone.query_result),"unbound component inputs remain supported");
    struct CommunicationInput {unsigned notices=0,refreshes=0,terminated=0;} communication;
    struct ExpectedTermination {};
    peripheral_results::Api failed_api{};failed_api.user=&communication;
    failed_api.notice=[](void* p,const char16_t*,std::uint32_t){++static_cast<CommunicationInput*>(p)->notices;};
    failed_api.terminate=[](void* p){++static_cast<CommunicationInput*>(p)->terminated;throw ExpectedTermination{};};
    failed_api.refresh.vmm=reinterpret_cast<memory::Handle>(&communication);
    failed_api.refresh.config_set=[](memory::Handle h,std::uint64_t,std::uint64_t)->std::int32_t{
        ++reinterpret_cast<CommunicationInput*>(h)->refreshes;return 1;
    };
    r.due=1;r.buffer_scheduled=1;r.buffer_bytes=0;r.pointer_scheduled=r.query_scheduled=0;
    result.retries=0;result.last_communication=1;
    bool communication_terminated=false;
    try{for(unsigned i=0;i<11;++i)peripheral_results::consume(r,result,1+(i+1)*10000001ll,failed_api);}
    catch(const ExpectedTermination&){communication_terminated=true;}
    check(communication_terminated&&communication.terminated==1&&communication.refreshes==11&&communication.notices==22,
        "local progress removal preserves the real incomplete-read communication shutdown");
    peripheral_requests=nullptr;r=saved_reads;app.peripheral_results=saved_results;
    app.session.pacing.active.store(saved_active);app.target.eprocess=saved_process;
    app.target.flags=saved_target_flags;
    app.system_discovery.offsets.fields[3]=saved_offset;
    for(unsigned i=0;i<flags.size();++i)*flags[i]=saved_flags[i];
}
}
int main(){
    using namespace neptune;
    char computer[256]{};DWORD length=sizeof(computer);
    if(!GetComputerNameA(computer,&length)||std::string(computer)!="PC-20260922EB2")return 90;
    const auto subkey="Software\\NeptuneRecoveryTests\\ApplicationOwner-"+std::to_string(GetCurrentProcessId());
    HKEY key=nullptr;DWORD disposition=0;
    if(RegCreateKeyExA(HKEY_CURRENT_USER,subkey.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&key,&disposition)||disposition!=REG_CREATED_NEW_KEY)return 91;
    RegCloseKey(key);
    config::Win32StorageContext storage{GetProcessHeap(),HKEY_CURRENT_USER,subkey.c_str(),fail};
    CRITICAL_SECTION lock;InitializeCriticalSection(&lock);
    std::array<std::uint8_t,16> iv{};Failures failures;
    application::Services services{{nullptr,allocate,release,memory_fail},failures,
        config::make_win32_file_api(storage),config::make_win32_config_registry(storage),
        {&lock,allocate,release,clock,enter,leave},{nullptr,text_allocate,text_release,sleep},
        iv,1000,{nullptr,host_allocate,release},recovered::make_win32_process_lookup_environment()};
    std::uint8_t mode=0,draw=0,timing=0,escape=0,rank_blocked=0;
    std::uint32_t blocker=0;float x=0,y=0;std::uint16_t keys=0;
    auto business_state=std::make_unique<business_owner::Owner>();
    auto& reads=business_state->reads;auto& identities=business_state->identity_advance;auto& local=business_state->local;
    business_owner::Globals globals{mode,draw,blocker,x,y,timing,escape,keys,rank_blocked};
    auto business=business_state->application_bindings(globals);
    auto owner=std::make_unique<application::Owner>(services,business,".");
    auto render=owner->render_owners();
    unsigned checks=0;bool ok=true;
    const auto check=[&](bool condition){++checks;ok=ok&&condition;};
    unsigned peripheral_checks=0,peripheral_failures=0;
    check_peripheral_bindings(*owner,[&](bool condition,const char* label){
        ++peripheral_checks;check(condition);
        if(!condition){++peripheral_failures;std::cerr<<"peripheral binding: "<<label<<'\n';}
    });
    // Reference/lifetime and explicit request scheduling checks. Missing VMM/Embree ports are never
    // executed and never reported as successful business outputs.
    object_catalog::State catalog_state{};object_catalog::Remote remote{};object_catalog::Memory catalog_memory{};
    classification_tables::Catalog catalog{{owner->mode1_names,catalog_state},remote,catalog_memory};
    business_read_cycle::geometry::OcclusionApi queries{};
    business_owner::DrawViews views{*business_state,*owner,globals,catalog,queries};
    auto& cache=business_state->mode1_names;auto& world=business_state->world;
    check(&cache==&owner->mode1_names&&&cache==&render.mode1_names);
    check(world.bounds.storage()==&cache.first&&views.radar.object.bounds.storage()==&cache.first);
    check(&business_state->entry().metadata==&cache.last);
    check(views.radar.default_world.address==&cache.sentinel);
    object_names::reset(cache,object_names::Variant::mode1,services.memory);
    check(world.bounds==object_task_stages::BoundsView(cache.sentinel));
    check(business_state->entry().metadata==&cache.sentinel);
    object_names::Entry first_world{},next_world{};
    first_world.reserved_08=(std::uint64_t(19)<<32)|100000u;
    first_world.name=u"First world";
    static const char map_payload[]="MOD_Main";
    first_world.secondary_name=reinterpret_cast<const char16_t*>(map_payload);
    cache.first=&first_world;cache.last=&next_world;
    check(world.bounds.get().extent()==100000&&world.bounds.get().category()==19);
    check(world.bounds.get().name()==first_world.name&&world.bounds.get().payload()==map_payload);
    check(views.radar.object.bounds.get().address==&first_world&&business_state->entry().metadata==&next_world);
    world.bounds=&next_world;
    check(cache.first==&next_world&&views.radar.object.bounds.get().address==&next_world);
    business_state->entry().metadata=&first_world;check(cache.last==&first_world);
    object_names::reset(cache,object_names::Variant::mode1,services.memory);
    check(world.bounds.get().address==&cache.sentinel&&business_state->entry().metadata==&cache.sentinel);
    check(views.radar.object.bounds==views.radar.default_world);
    check(&views.map_actors.drawing==&views.actors&&&views.map_actors.state==&business_state->map_draw);
    check(&views.map_frame.actors==&views.map_actors&&&views.map_frame.worlds==&cache);
    check(&views.map_frame.followup==&business_state->followup&&&views.map_frame.render==&owner->options);
    check(&views.map_frame.post_primary==&business_state->post_primary);
    cache.first=&first_world;
    check(views.map_frame.worlds.first==&first_world&&world.bounds.get().address==&first_world);
    cache.first=&cache.sentinel;
    business_read_cycle::VehiclePartCandidate vehicle_candidate{};
    business_read_cycle::ProjectileCandidate projectile_candidate{};
    auto final=business_state->final_target_context(vehicle_candidate,projectile_candidate);
    check(&final.state==&business_state->final_target&&&final.motion==&business_state->target_motion);
    check(&final.controls==&business_state->final_controls&&&final.vehicle==&vehicle_candidate&&&final.projectile==&projectile_candidate);
    check(&final.actors==&business_state->actor_draw&&&final.aim==&business_state->actor_aim);
    check(&final.selected_valid==&business_state->actor_selected_valid&&&final.world==&reads.world&&&final.selected==&business_state->selected_projection);
    final.state.vehicle_selected=2;business_state->final_controls.preferred_bone_mask=16;
    vehicle_candidate.address=0x12345678;business_state->actor_selected_valid=1;
    check(business_state->final_target.vehicle_selected==2&&final.controls.preferred_bone_mask==16&&final.vehicle.address==0x12345678&&final.selected_valid==1);
    business_read_cycle::VehicleCandidate output_vehicle{};
    auto retained=business_state->retained_target_context(*owner,output_vehicle);
    check(&retained.state==&business_state->retained_target&&retained.state.kind==-1);
    check(&retained.frame==&reads&&&retained.camera==&business_state->results);
    check(&retained.menu_visible==&owner->interaction.shown&&&retained.options==&owner->configuration.storage&&&retained.keys==&owner->keys);
    check(&retained.sharing==&business_state->sharing&&&retained.peers==&business_state->peers);
    check(&retained.post==&business_state->post_primary&&&retained.aim==&business_state->actor_aim&&&retained.vehicle==&output_vehicle);
    check(business_state->trajectory_slots.entries.size()==4&&business_state->trajectory_slots.entries[3].active==0);
    auto cycling=business_state->retained_cycle_context(retained,*owner);
    check(&cycling.shared==&retained&&&cycling.state==&business_state->retained_cycle&&&cycling.actors==&business_state->actors);
    check(&cycling.selected==&business_state->selected_projection&&&cycling.projection==&business_state->projection&&&cycling.metrics==&owner->session.metrics);
    auto aim=business_state->aim_controller_context(*owner);
    check(&aim.state==&business_state->aim_controller&&&aim.prediction==&business_state->aim_prediction);
    check(&aim.target==&business_state->final_target&&&aim.controls==&business_state->final_controls);
    check(&aim.metadata==business_state->entry().metadata&&&aim.path_warning==&business_state->primary_advance.path_warning);
    check(&aim.timing_rate==&owner->session.fps.fps&&&aim.random_seed==&owner->session.clock.palette.random_seed);
    check(&aim.target_motion==&business_state->target_motion&&&aim.selected_motion==&business_state->selected_motion);
    check(&aim.device==&owner->devices().state()&&&aim.device_environment==&owner->devices().environment());
    aim.state.pending={12,-34};aim.random_seed=0x12345678;owner->session.fps.fps=144;
    check(business_state->aim_controller.pending[1]==-34&&owner->session.clock.palette.random_seed==0x12345678&&aim.timing_rate==144);
    auto aim_projection=business_state->aim_projection_context(*owner);
    check(&aim_projection.camera==&business_state->results&&&aim_projection.derived==&business_state->derived&&&aim_projection.metrics==&owner->session.metrics);
    auto retained_drawing=business_state->retained_draw_context(*owner,aim_projection);
    check(&retained_drawing.state.label==&business_state->hotkeys.last_message&&&retained_drawing.selection==&reads.selection);
    check(&retained_drawing.language==&owner->settings.language_id&&&retained_drawing.projection==&aim_projection&&&retained_drawing.writer==&owner->frames.writer);
    retained_drawing.state.label=u"[Enemy]";
    check(business_state->hotkeys.last_message==retained_drawing.state.label);
    business_state->hotkeys.last_message=u"shared hotkey label";
    check(retained_drawing.state.label==business_state->hotkeys.last_message);
    business_read_cycle::AimActivationFrame activation_frame{};
    auto activation=business_state->aim_activation_context(*owner,aim,activation_frame,vehicle_candidate,projectile_candidate,views.occlusion);
    check(&activation.flags==&business_state->aim_activation_flags&&&activation.state==&business_state->aim_activation);
    check(&activation.local==&activation_frame&&&activation.smoothing==&business_state->aim_smoothing&&&activation.controller==&aim);
    check(&activation.aim==&business_state->actor_aim&&&activation.bones==&business_state->bones);
    check(&activation.vehicle==&vehicle_candidate&&&activation.projectile==&projectile_candidate&&&activation.selected_valid==&business_state->actor_selected_valid);
    check(&activation.aim_enabled==&business_state->hotkeys.aim_enabled&&&activation.menu_visible==&owner->interaction.shown&&&activation.keys==&owner->keys);
    check(&activation.geometry==&views.occlusion&&&activation.writer==&owner->frames.writer);
    activation.state.fire_ticks=125;activation.flags.fire_latched=1;
    check(business_state->aim_activation.fire_ticks==125&&business_state->aim_activation_flags.fire_latched==1);
    business_read_cycle::PostReadGate trigger_gate{};
    auto trigger=business_state->aim_trigger_context(activation,views.visibility,trigger_gate);
    check(&trigger.state==&business_state->aim_trigger&&trigger.state.last_ammunition==-1);
    check(&trigger.activation==&activation&&&trigger.visibility==&views.visibility&&&trigger.gate==&trigger_gate);
    trigger.state.next=9;trigger.state.history[9].ticks=123456;
    check(business_state->aim_trigger.next==9&&business_state->aim_trigger.history[9].ticks==123456);
    check(business_state->landing_candidates.points.size()==101&&business_state->landing_candidates.body.size()==16);
    check(&business_state->landing_solution!=&business_state->landing_candidates.solution);
    check(business_state->landing_chart.points.size()==101&&business_state->landing_labels.lines.size()==5);
    auto landing_control=business_state->landing_control_context(*owner,aim);
    check(&landing_control.state==&business_state->landing_control&&&landing_control.common==&aim);
    check(&landing_control.selection==&reads.selection&&&landing_control.keys==&owner->keys);
    business_read_cycle::geometry::HitContext landing_hit{business_state->geometry,business_state->tasks.world.valid,business_state->scenes,nullptr,nullptr};
    auto landing_flow=business_state->landing_flow_context(*owner,aim_projection,landing_hit,views.occlusion);
    check(&landing_flow.candidates==&business_state->landing_candidates&&&landing_flow.solution==&business_state->landing_solution);
    check(&landing_flow.chart==&business_state->landing_chart&&&landing_flow.labels==&business_state->landing_labels);
    check(&landing_flow.selection==&reads.selection&&&landing_flow.retained_kind==&business_state->retained_target.kind);
    check(&landing_flow.detailed==&owner->configuration.storage.values[0xba]&&&landing_flow.language==&owner->settings.language_id);
    check(&landing_flow.last_message==&business_state->hotkeys.last_message&&&landing_flow.projection==&aim_projection);
    check(&landing_flow.fonts==&owner->session.fonts&&&landing_flow.writer==&owner->frames.writer);
    check(&landing_flow.hit==&landing_hit&&&landing_flow.occlusion==&views.occlusion);
    landing_control.state.stalled=11;landing_control.state.inverted=1;
    check(business_state->landing_control.stalled==11&&business_state->landing_control.inverted==1);
    auto output=business_state->output_control_context(*owner,aim);
    check(&output.state==&business_state->output_control&&&output.flags==&business_state->aim_activation_flags);
    check(&output.common==&aim&&&output.keys==&owner->keys);
    check(&output.ready_snapshot==&business_state->entry().ready_snapshot&&&output.ready_snapshot==&reads.controls.ready_a);
    output.state.delayed=1;output.state.interval=27;
    check(business_state->output_control.delayed==1&&business_state->output_control.interval==27);
    business_read_cycle::DirectLaunchFrame launch_frame{};
    business_read_cycle::LaunchPreparedFrame prepared_frame{};
    auto direct=business_state->direct_launch_context(activation,launch_frame);
    auto preparation=business_state->launch_preparation_context(direct,prepared_frame);
    auto preview=business_state->launch_preview_context(preparation,landing_hit);
    auto launch=business_state->launch_flow_context(*owner,preview);
    check(&direct.state==&business_state->direct_launch&&&direct.local==&launch_frame);
    check(&direct.activation==&activation&&&direct.selected==&business_state->selected_projection);
    check(&preparation.origin==&business_state->launch_origin&&&preparation.state==&business_state->launch_preparation);
    check(&preparation.common==&direct&&&preparation.local==&prepared_frame&&&preparation.actors==&business_state->actors);
    check(&preview.preparation==&preparation&&&preview.preview==&business_state->launch_preview);
    check(&preview.lifecycle==&business_state->launch_lifecycle&&&preview.slots==&business_state->trajectory_slots&&&preview.hits==&landing_hit);
    check(&launch.preview==&preview&&&launch.display==&business_state->launch_display);
    check(&launch.retention==&business_state->launch_retention&&&launch.search==&business_state->launch_search);
    check(&launch.recoil==&business_state->recoil_compensation&&&launch.ready_snapshot==&reads.controls.ready_a);
    check(&launch.allow_selected==&business_state->actor.force&&&launch.scalars==&business_state->primary_stage.previous_scalars);
    check(&launch.language==&owner->settings.language_id);
    check(preparation.state.duration==5.f&&preview.lifecycle.last_mode==5&&preview.lifecycle.release_time==-1.f);
    check(launch.search.best_metric==std::numeric_limits<float>::max()&&launch.search.lowest_pitch==std::numeric_limits<float>::max()&&launch.search.highest_pitch==-std::numeric_limits<float>::max());
    check(launch.recoil.previous==business_read_cycle::AimVector{10000.f,10000.f,10000.f});
    business_read_cycle::PrimaryDrawContext primary_draw{views.items,business_state->primary,
        business_state->hotkeys.vehicle_enabled,business_state->primary_trajectories,landing_hit};
    check(&primary_draw.trajectories==&business_state->primary_trajectories&&&primary_draw.primary_table==&business_state->primary);
    check(&primary_draw.vehicles_enabled==&business_state->hotkeys.vehicle_enabled&&&primary_draw.geometry==&landing_hit);
    check(static_cast<const void*>(&primary_draw.trajectories)!=static_cast<const void*>(&preview.slots));
    auto& sharing=business_state->sharing;auto& sharing_local=business_state->sharing_local;
    sharing.selected_identifier=51;sharing.selection_committed=1;sharing.selected_since=99;
    sharing_local.last_poll=100;sharing_local.was_connected=1;
    auto* sharing_bytes=reinterpret_cast<std::uint8_t*>(&sharing);
    std::memset(sharing_bytes+0x29c5bc-0x296840,0x5a,0x6e0);
    std::memset(sharing_bytes+0x29cd10-0x296840,0xa5,0x14a0);
    check(business_read_cycle::update_offline_sharing(sharing_local,sharing,1100));
    check(sharing.selected_identifier==51&&sharing_local.last_poll==100&&sharing_local.was_connected==0);
    bool disconnected_clear=true;
    for(unsigned i=0;i<0x6e0;++i)disconnected_clear&=sharing_bytes[0x29c5bc-0x296840+i]==0;
    for(unsigned i=0;i<0x14a0;++i)disconnected_clear&=sharing_bytes[0x29cd10-0x296840+i]==0;
    check(disconnected_clear);
    check(business_read_cycle::update_offline_sharing(sharing_local,sharing,1101));
    check(sharing.selected_identifier==0&&sharing.selected_since==0&&sharing.selection_committed==0&&sharing_local.last_poll==1101);
    sharing.active_identifier=7;
    check(!business_read_cycle::update_offline_sharing(sharing_local,sharing,10000)&&sharing.active_identifier==7&&sharing_local.last_poll==1101);
    sharing.active_identifier=0;
    business_state->primary_stage.previous_scalars={2.f,3.f};business_state->actor.force=1;
    launch_frame.controller_used=1;launch.retention.identity=12345;
    check(launch.scalars[1]==3.f&&launch.allow_selected==1&&direct.local.controller_used==1&&business_state->launch_retention.identity==12345);
    auto output_status=business_state->output_status_context(*owner,views.radar);
    check(&output_status.scratch==&launch.display&&&output_status.label==&business_state->hotkeys.last_message);
    check(&output_status.selection==&business_state->selection&&&output_status.projection==&business_state->actor_projection);
    check(&output_status.actors==&business_state->actor_draw&&&output_status.lookup==&views.radar);
    check(&output_status.fonts==&owner->session.fonts&&&output_status.writer==&owner->frames.writer);
    check(&output_status.ticks==&owner->session.clock.now&&&output_status.clock_divisor==&owner->session.clock.divisor);
    check(&output_status.language==&owner->settings.language_id&&&output_status.options==&owner->configuration.storage);
    auto output_marks=business_state->output_marks_context(*owner,globals);
    check(&output_marks.entry.ready_snapshot==&reads.controls.ready_a&&&output_marks.entry.selected==&reads.selection.actor);
    check(&output_marks.camera==&business_state->results&&&output_marks.object==&business_state->object&&&output_marks.display==&business_state->display);
    check(&output_marks.center_x==&x&&&output_marks.center_y==&y&&&output_marks.writer==&owner->frames.writer);
    check(&views.items.frame==&reads&&&views.items.selected_task==&business_state->tasks.selected);
    check(&views.items.catalog.cache==&owner->mode1_names&&&views.items.catalog.pool==&catalog_state.pool);
    check(&views.items.options==&owner->configuration.storage&&&views.items.writer==&owner->frames.writer);
    check(&views.items.camera==&business_state->results&&&views.items.projection==&business_state->projection);
    check(&views.items.metrics==&owner->session.metrics&&&views.items.bones==&business_state->bones);
    check(&views.items.state==&business_state->item_draw&&&views.items.hotkeys==&business_state->hotkeys);
    check(&views.occlusion.publication==&business_state->geometry&&&views.occlusion.world_valid==&business_state->tasks.world.valid);
    check(&views.occlusion.scenes==&business_state->scenes&&&views.occlusion.api==&queries);
    check(&views.visibility.geometry==&views.occlusion&&&views.visibility.origin==&business_state->object_view.origin);
    check(&views.actors.common==&views.items&&&views.actors.visibility==&views.visibility&&&views.actors.radar==&views.radar);
    check(&views.actors.state==&business_state->actor_draw&&&views.actors.aim==&business_state->actor_aim);
    check(&views.actors.fonts==&owner->session.fonts&&&views.actors.motion==&business_state->selected_motion);
    check(&views.actors.draw_ticks==&owner->session.clock.now&&&views.actors.clock_divisor==&owner->session.clock.divisor);
    check(&views.actors.blocked==&rank_blocked&&&views.actors.center_x==&x&&&views.actors.center_y==&y);
    check(&views.radar.sharing==&business_state->sharing&&&views.radar.peers==&business_state->peers);
    check(&views.radar.selected_identity==&business_state->actor.selected_identity&&&views.radar.actors==&business_state->actors);
    const auto tail_colors=business_state->tail_colors();
    check(&tail_colors.icon_height==&business_state->actor_draw.text.line_normal&&tail_colors.special.data()==business_state->actor_draw.colors.data()+2);
    business_state->actor_draw.colors[5]=0xff123456;business_state->actor_draw.text.line_normal=21;
    check(tail_colors.special[3]==0xff123456&&tail_colors.icon_height==21);
    owner->session.clock.now=989898;owner->session.clock.divisor=10000;x=400;y=300;
    check(views.actors.draw_ticks==989898&&views.actors.clock_divisor==10000&&views.actors.center_x==400&&views.actors.center_y==300);
    business_state->peers.count=17;business_state->tasks.world.valid=2;business_state->actor.selected_identity=0x1234;
    check(views.radar.peers.count==17&&views.occlusion.world_valid==2&&views.radar.selected_identity==0x1234);
    check(&owner->timing.last==&reads.time.fast_ticks);
    check(&owner->timing.milliseconds==&reads.time.milliseconds);
    check(&owner->timing.interval==&reads.time.frame_interval);
    check(&render.timing.last==&reads.time.fast_ticks);
    check(&render.timing.milliseconds==&reads.time.milliseconds);
    check(&render.timing.interval==&reads.time.frame_interval);
    check(&render.timing.sequence==&owner->timing_counters.sequence);
    owner->timing.last=87654321;check(reads.time.fast_ticks==87654321);
    reads.time.milliseconds=12345;check(render.timing.milliseconds==12345);
    render.timing.interval=4444;check(reads.time.frame_interval==4444);
    check(&render.message_head==&owner->message_head);
    check(&render.settings==&owner->settings);
    check(&render.language_names==&owner->language_names);
    check(&render.peripheral_pid==&owner->peripheral_pid);
    check(&render.inactive_scatter==&owner->inactive_scatter);
    check(&render.device==&owner->devices().state());
    check(owner->devices().state().language_source==&owner->settings.language_id);
    owner->settings.language_id=7;check(*owner->devices().state().language_source==7);
    check(owner->radar_owner_shared());
    owner->radar.connected=1;check(reads.chains.available_value()==1);
    owner->radar.connected=0;check(reads.chains.available_value()==0);
    owner->session.clock.now=123456789;check(owner->notification_view().now==123456789);
    owner->settings.popup_notifications=1;check(owner->notification_view().pending==1);
    auto messages=owner->message_view();messages.active=1;check(owner->interaction.capture.block_controls==1);
    neptune::messages::post(messages,services.messages,0,u"native shared message",nullptr);
    check(owner->message_head!=nullptr&&render.message_head==owner->message_head);
    check(owner->message_head&&std::u16string(owner->message_head->text)==u"native shared message");
    owner->device_startup().cancel();check(owner->interaction.close_requested==1);
    check(owner->renderer()==nullptr&&owner->vmm==0); // No fake readiness/producer.
    check(owner->vmm_speed==0.0f);
    display::RectangleSource rectangle_source{};std::uint32_t mixing_word=0x12345;
    auto discovery=owner->discovery_view(rectangle_source,"Neptune1111D.exe",mixing_word);
    check(&discovery.handle==&owner->vmm && &discovery.pid==&owner->peripheral_pid);
    check(&discovery.ready==&timing && &discovery.mixing_word==&mixing_word);
    check(&discovery.keyboard==&owner->peripheral.source && &discovery.cursor==&owner->peripheral.pointer_source);
    check(&discovery.display==&rectangle_source && &discovery.scatter==&owner->inactive_scatter);
    check(&discovery.rectangle==&owner->session.scale.target_rectangle);
    discovery.keyboard=0x12345678;discovery.cursor=0x87654321;discovery.ready=1;discovery.pid=0x80001700;
    check(render.peripheral.source==0x12345678&&render.peripheral.pointer_source==0x87654321);
    check(render.peripheral_pid==0x80001700&&timing==1);
    discovery.display.root_address=0x12340000;discovery.rectangle.right=2560;
    check(rectangle_source.root_address==0x12340000&&owner->session.scale.target_rectangle.right==2560);
    discovery.keyboard=0;discovery.cursor=0;discovery.ready=0;discovery.pid=0;
    discovery.display={};discovery.rectangle={};
    bool missing_device_rejected=false;
    try{owner->optimize_device(nullptr,nullptr,nullptr);}catch(const std::logic_error&){missing_device_rejected=true;}
    check(missing_device_rejected&&owner->vmm_speed==0.0f&&owner->vmm==0);
    bool missing_layout_device_rejected=false;
    try{owner->discover_process_fields(mixing_word);}catch(const std::logic_error&){missing_layout_device_rejected=true;}
    check(missing_layout_device_rejected&&owner->kernel_identity.pdb_name.empty());
    check(owner->process_fields.vm==0&&owner->process_fields.working_set_page==0&&
        owner->process_fields.section_base==0&&owner->process_fields.create_time==0);
    auto selected_target=owner->target_view();
    check(&selected_target.handle==&owner->vmm&&&selected_target.pid==&owner->target.pid);
    check(&selected_target.eprocess==&owner->target.eprocess&&&selected_target.creation_time==&owner->target.creation_time);
    check(&selected_target.image_base==&owner->target.image_base&&&selected_target.kernel_pid==&owner->peripheral_pid);
    check(&selected_target.layout==&owner->process_layout);
    check(&owner->image.target()==&owner->target&&&owner->image.handle()==&owner->vmm);
    check(owner->image.page.size()==4096&&owner->image.state.timestamp==0);
    bool missing_image_device_rejected=false;
    try{owner->discover_target_image();}catch(const std::logic_error&){missing_image_device_rejected=true;}
    check(missing_image_device_rejected&&owner->initialization.local_ready.load()==0);
    check(owner->select_target_once(mixing_word,nullptr,nullptr)==vmm_discovery::TargetSelectionStatus::unavailable);
    check(owner->target.pid==0&&owner->target.eprocess==0&&owner->initialization.local_ready.load()==0);
    owner->create_startup_event();
    check(owner->initialization.event!=nullptr&&render.initialization.event==owner->initialization.event);
    check(owner->initialization.status==0&&owner->initialization.local_ready.load()==0&&owner->settings.popup_notifications==1);
    check(WaitForSingleObject(owner->initialization.event,0)==WAIT_TIMEOUT);
    check(!render_session::finish_local_startup(owner->initialization,owner->settings.popup_notifications,0,owner->interaction.shown));
    const auto startup=CreateThread(nullptr,0,initialize_business,owner.get(),0,nullptr);
    check(startup!=nullptr);
    const auto deadline=GetTickCount64()+5000;
    while(!owner->initialization.local_ready.load()&&GetTickCount64()<deadline)Sleep(1);
    check(owner->initialization.local_ready.load()==1&&local.initialized());
    check(local.flags()==identities.account_flags&&identities.account_flags!=nullptr);
    bool zeroed=true;
    if(identities.account_flags){const auto* bytes=reinterpret_cast<const unsigned char*>(identities.account_flags);
        for(std::size_t i=0;i<0x180000;++i)zeroed=zeroed&&bytes[i]==0;}
    else zeroed=false;
    check(zeroed&&local.requests.head==nullptr&&local.requests.tail==nullptr);
    check(WaitForSingleObject(startup,0)==WAIT_TIMEOUT);
    check(!render_session::finish_local_startup(owner->initialization,owner->settings.popup_notifications,1,owner->interaction.shown));
    check(WaitForSingleObject(startup,0)==WAIT_TIMEOUT);
    check(render_session::finish_local_startup(owner->initialization,owner->settings.popup_notifications,0,owner->interaction.shown));
    check(WaitForSingleObject(startup,5000)==WAIT_OBJECT_0);
    DWORD startup_result=0xffffffffu;GetExitCodeThread(startup,&startup_result);CloseHandle(startup);
    check(startup_result==WAIT_OBJECT_0&&owner->settings.popup_notifications==0&&owner->interaction.shown==1);
    check(WaitForSingleObject(owner->initialization.event,0)==WAIT_TIMEOUT); //Auto-reset consumed by the actual wait.
    local.enqueue(0xaabbccdd,2);local.enqueue(0,0xff);
    check(local.requests.head&&local.requests.head->identifier==0xaabbccdd&&local.requests.head->operation==2);
    check(local.requests.head&&local.requests.head->next==local.requests.tail&&local.requests.tail->identifier==0&&local.requests.tail->operation==0xff&&local.requests.tail->next==nullptr);
    EnterCriticalSection(&local.requests.lock);
    const auto enqueue=CreateThread(nullptr,0,enqueue_request,&local,0,nullptr);
    check(enqueue!=nullptr&&WaitForSingleObject(enqueue,20)==WAIT_TIMEOUT);
    LeaveCriticalSection(&local.requests.lock);
    check(WaitForSingleObject(enqueue,5000)==WAIT_OBJECT_0);CloseHandle(enqueue);
    check(local.requests.tail->identifier==0x12345678&&local.requests.tail->operation==6&&local.requests.tail->next==nullptr);
    std::ostringstream queue;queue<<'[';bool first_request=true;
    for(auto* request=local.requests.head;request;request=request->next){
        if(!first_request)queue<<',';
        first_request=false;queue<<'['<<request->identifier<<','<<unsigned(request->operation)<<']';
    }
    queue<<']';
    EnterCriticalSection(&local.identity_lock);LeaveCriticalSection(&local.identity_lock);
    std::ostringstream transitions;transitions<<'[';bool first=true;
    for(unsigned ready: {0u,1u,2u,255u})for(unsigned blocked: {0u,1u,2u,255u})for(unsigned shown: {0u,1u}){
        owner->initialization.local_ready.store(static_cast<std::uint8_t>(ready));
        owner->settings.popup_notifications=1;owner->interaction.shown=static_cast<std::uint8_t>(shown);
        const auto result=render_session::finish_local_startup(owner->initialization,owner->settings.popup_notifications,
            static_cast<std::uint8_t>(blocked),owner->interaction.shown);
        const auto signaled=WaitForSingleObject(owner->initialization.event,0)==WAIT_OBJECT_0;
        if(!first)transitions<<',';
        first=false;
        transitions<<'['<<ready<<','<<blocked<<','<<shown<<','<<result<<','<<unsigned(owner->interaction.shown)<<','
            <<unsigned(owner->settings.popup_notifications)<<','<<signaled<<']';
    }
    transitions<<']';
    while(owner->message_head){auto* node=owner->message_head;owner->message_head=node->next;release(nullptr,node->text);release(nullptr,node);}
    release(nullptr,cache.buckets);cache.buckets=nullptr;
    owner.reset();DeleteCriticalSection(&lock);RegDeleteTreeA(HKEY_CURRENT_USER,subkey.c_str());
    std::cout<<"{\"scope\":\"native owner, request scheduling, local business initialization, shared event and queue only; no application/DMA acceptance\",\"checks\":"<<checks<<",\"pass\":"<<(ok?"true":"false")<<",\"peripheral_checks\":"<<peripheral_checks<<",\"peripheral_failures\":"<<peripheral_failures<<",\"identity_zeroed\":"<<(zeroed?"true":"false")<<",\"queue_cases\":"<<queue.str()<<",\"transition_cases\":"<<transitions.str()<<"}\n";
    return ok?0:1;
}
