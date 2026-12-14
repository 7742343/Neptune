// Test-only consumer of the real recovered Assembly::advance_frame. No
// business function is replaced. The no-world cases forbid all memory reads;
// ConfigSet is an explicitly recorded external boundary, not a DMA backend.
#include "../business_owner/business_owner.hpp"
#include "../business_owner/native_ports.hpp"
#include "../business_owner/frame_cleanup_text.hpp"
#include "../business_owner/frame_producer_binding.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include "../config_defaults/win32_storage.hpp"
#include "../position_sharing_reset/position_sharing_reset.hpp"
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <thread>

namespace n=neptune;
namespace q=n::business_read_cycle;
namespace {
std::atomic<unsigned> checks{0};unsigned frames=0,submissions=0,cleanup_routes=0;
void require(bool value,const char* what){++checks;if(!value)throw std::runtime_error(what);}
[[noreturn]] void fail(std::size_t){throw std::bad_alloc();}
[[noreturn]] void unexpected(){throw std::runtime_error("unexpected external call in no-world frame");}
void* allocate(void*,std::size_t n){auto* p=HeapAlloc(GetProcessHeap(),0,n);if(!p)fail(n);return p;}
void release(void*,void* p){if(p)HeapFree(GetProcessHeap(),0,p);}
void* reallocate(void*,void* p,std::size_t n){if(!p)return allocate(nullptr,n);auto* out=HeapReAlloc(GetProcessHeap(),0,p,n);if(!out)fail(n);return out;}
struct Boundary {
    std::vector<std::uint64_t> refreshes;
    unsigned failed_refreshes=0,resets=0;
    bool refresh_result=true;
    const q::SelectionApi* selection=nullptr;
    const n::memory::Refresh* notice=nullptr;
    // Test-only hold at the REAL reset consumer, after69458 SetEvent and
    // before FrameProducer returns. It does not replace a business function.
    HANDLE reset_entered=nullptr,reset_release=nullptr;
    static std::int32_t config(n::memory::Handle h,std::uint64_t option,std::uint64_t value){
        require(value==0,"ConfigSet value");auto& b=*reinterpret_cast<Boundary*>(h);
        b.refreshes.push_back(option);return b.refresh_result;
    }
    static void failed(void* p,std::uint64_t option){auto& b=*static_cast<Boundary*>(p);++b.failed_refreshes;
        b.notice->failed_notice(b.notice->user,option);}
    static void reset(void* p){auto& b=*static_cast<Boundary*>(p);++b.resets;
        if(b.reset_entered){
            require(SetEvent(b.reset_entered),"post-event callback hold entered");
            require(WaitForSingleObject(b.reset_release,8000)==WAIT_OBJECT_0,"bounded callback release");
        }
        b.selection->reset_sharing(b.selection->user);
    }
};
// Explicit API inputs, not a DMA/game simulator. The only readable range is
// the declared48-byte empty geometry descriptor; all other calls fail loudly.
struct GeometryInput {
    bool live=false;std::uint64_t address=0;std::uint32_t pid=0;
    void* output=nullptr;std::uint32_t* received=nullptr;HANDLE consumed=nullptr;
    std::array<std::uint8_t,48> bytes{};unsigned reads=0;
};
std::array<GeometryInput,2> geometry_input{};unsigned initialized=0,closed=0;
// Reuse this consumer's explicit function-input boundary for the main
// scatter lifecycle. It never handles DMA reads or fabricates game data.
struct MainScatterInput {bool accept=false,live=false;unsigned calls=0,closed=0;} main_scatter;
n::memory::Handle main_initialize(n::memory::Handle vmm,std::uint32_t pid,std::uint32_t flags){
    require(vmm==0x12340000&&pid==(123u|0x80000000u)&&flags==0,"main scatter reads target user and kernel mappings");
    ++main_scatter.calls;require(!main_scatter.live,"main scatter not overwritten");
    main_scatter.live=main_scatter.accept;
    return main_scatter.live?reinterpret_cast<n::memory::Handle>(&main_scatter):0;
}
void main_close(n::memory::Handle handle){
    require(handle==reinterpret_cast<n::memory::Handle>(&main_scatter)&&main_scatter.live,"main scatter close owner");
    main_scatter.live=false;++main_scatter.closed;
}
n::memory::Handle geometry_initialize(n::memory::Handle vmm,std::uint32_t pid,std::uint32_t flags){
    require(vmm==0x12340000&&pid==0&&flags==0,"geometry initialization ABI");
    auto& input=geometry_input[initialized++%2];require(!input.live,"scatter not reused before close");input.live=true;
    return reinterpret_cast<n::memory::Handle>(&input);
}
GeometryInput& geometry_handle(n::memory::Handle h){
    auto* p=reinterpret_cast<GeometryInput*>(h);require(p==&geometry_input[0]||p==&geometry_input[1],"declared scatter owner");
    require(p->live,"live scatter");return *p;
}
std::int32_t geometry_read(n::memory::Handle h,std::uint64_t address,std::uint32_t size,void* output,std::uint32_t* received){
    auto& i=geometry_handle(h);require(address==i.address&&size==48&&received&&!i.output,"declared descriptor range");
    i.output=output;i.received=received;*received=0;return 1;
}
std::int32_t geometry_execute(n::memory::Handle h,std::uint32_t flags){
    auto& i=geometry_handle(h);require(flags==0x1234&&i.output&&i.received,"descriptor execution ABI");
    std::memcpy(i.output,i.bytes.data(),i.bytes.size());*i.received=48;++i.reads;return 1;
}
std::int32_t geometry_clear(n::memory::Handle h,std::uint32_t pid,std::uint32_t flags){
    auto& i=geometry_handle(h);require(pid==i.pid&&flags==0&&i.output,"current target PID alias");
    i.output=nullptr;i.received=nullptr;require(SetEvent(i.consumed),"descriptor consumed event");return 1;
}
void geometry_close(n::memory::Handle h){auto& i=geometry_handle(h);require(!i.output,"drained descriptor");i.live=false;++closed;}
std::int32_t no_clear(n::memory::Handle,std::uint32_t,std::uint32_t){unexpected();}
void no_close(n::memory::Handle){unexpected();}
std::int32_t no_execute(n::memory::Handle){unexpected();}
std::int32_t no_execute_read(n::memory::Handle,std::uint32_t){unexpected();}
std::int32_t no_read(n::memory::Handle,std::uint64_t,std::uint32_t,void*,std::uint32_t*){unexpected();}
std::int32_t no_write(n::memory::Handle,std::uint64_t,const void*,std::uint32_t){unexpected();}
std::int32_t no_plain(n::memory::Handle,std::uint32_t,std::uint64_t,void*,std::uint32_t){unexpected();}
std::int32_t no_remote(n::memory::Handle,std::uint32_t,std::uint64_t,void*,std::uint32_t,std::uint32_t*,std::uint64_t){unexpected();}
void no_fast(std::uint32_t){unexpected();}
std::int64_t no_clock(void*){unexpected();}
}
int main(int argc,char** argv){
    try{
        require(argc==2||argc==4,"original Embree directory [loopback-port output-directory]");
        const bool radar_test=argc==4;
        const std::filesystem::path radar_output=radar_test?argv[3]:"";
        unsigned radar_published=0;
        char computer[256]{};DWORD length=sizeof(computer);
        require(GetComputerNameA(computer,&length)&&std::string(computer)=="PC-20260922EB2","EB2 execution identity");
        const auto subkey="Software\\NeptuneRecoveryTests\\FramePipeline-"+std::to_string(GetCurrentProcessId());
        HKEY key=nullptr;DWORD disposition=0;
        require(!RegCreateKeyExA(HKEY_CURRENT_USER,subkey.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&key,&disposition)&&disposition==REG_CREATED_NEW_KEY,"private test registry");
        RegCloseKey(key);
        std::array<std::uint8_t,16> iv{}; // no device encryption in this declared-input test
        const auto directory=radar_test?radar_output.string():std::filesystem::path(argv[1]).parent_path().string();
        n::application::NativeServices platform(directory,"frame_pipeline_native_consumer.exe",iv,
            {HKEY_CURRENT_USER,subkey,subkey+"\\Microsoft"});
        const auto services=platform.services();
        std::uint8_t mode=2,draw=0,timing=0,escape=0,rank_blocked=0;
        std::uint32_t blocker=0;float x=960,y=540;std::uint16_t previous_keys=0;
        n::business_owner::Globals globals{mode,draw,blocker,x,y,timing,escape,previous_keys,rank_blocked};
        auto business=std::make_unique<n::business_owner::Owner>();
        auto app=std::make_unique<n::application::Owner>(services,business->application_bindings(globals),".");
        platform.bind(*app);
        business->local.initialize({services.memory.user,services.memory.allocate,services.memory.release});
        auto native_ports=std::make_unique<n::business_owner::NativePorts>(platform,*app,*business,directory);
        require(app->configuration.storage.sharing_data()==reinterpret_cast<std::uint8_t*>(&business->sharing.config),"sharing bound before startup configuration");
        app->create_startup_event();
        require(app->peripheral.canonical_mode==&app->session.pacing.active,"canonical2E8203 binding");
        require(n::embree_runtime::load_checked(argv[1]).ready,"original Embree loader");
        q::geometry::ShutdownApi shutdown{};require(q::geometry::bind_shutdown(shutdown),"actual shutdown binding");
        n::object_names::reset(business->mode1_names,n::object_names::Variant::mode1,services.memory);
        n::business::reset(business->actors,services.memory);
        app->session.metrics.width=1920;app->session.metrics.height=1080;
        app->session.metrics.half_width=960;app->session.metrics.half_height=540;
        app->session.metrics.line_heights.fill(16.f);app->session.metrics.font_sizes.fill(16.f);
        Boundary boundary;boundary.selection=&native_ports->selection();boundary.notice=&native_ports->peripheral().refresh;
        n::memory::System memory{};
        memory.operations.fill({geometry_initialize,no_clear,no_close,no_execute,no_execute_read,no_read,no_write});
        memory.operations[0].prepare_read=geometry_read;memory.operations[0].execute_read=geometry_execute;
        memory.operations[0].clear=geometry_clear;memory.operations[0].close=geometry_close;
        // Main handle is now acquired through Assembly's production startup
        // method below, not assigned a successful token by the frame test.
        n::memory::Refresh refresh{reinterpret_cast<n::memory::Handle>(&boundary),Boundary::config,&boundary,Boundary::failed};
        n::object_catalog::State catalog_state{};
        n::object_catalog::Remote remote{0,0,no_remote,no_fast};
        n::object_catalog::Memory catalog_memory{nullptr,allocate,reallocate};
        n::classification_tables::Catalog catalog{{business->mode1_names,catalog_state},remote,catalog_memory};
        n::object_task_reset::Memory reset_memory{nullptr,allocate,release};
        const auto& world_notice=native_ports->world_notice();const auto& diagnostic=native_ports->diagnostic_notice();
        const auto& identity_notice=native_ports->identity_notice();const auto& identity_advance_notice=native_ports->identity_advance_notice();
        const auto& auxiliary_notice=native_ports->auxiliary_notice();
        q::TaskEnvironment tasks{catalog,catalog_memory,reset_memory,world_notice,diagnostic,
            identity_notice,identity_advance_notice,auxiliary_notice,services.registry,business->mode1_names.sentinel};
        // Production decoder lifecycle is connected even in no-world frames.
        // The decoder consumes the actual startup target owner, not separate
        // local PID/base/time words. This no-world test has no valid instance;
        // geometry PID inputs below do not fabricate a valid decoder target.
        const auto target_view=app->target_view();
        require(&target_view.pid==&app->target.pid&&&target_view.eprocess==&app->target.eprocess,"decoder shares startup target owner");
        n::pointer_transform::VmmDecoder live_decoder{target_view,{}};
        const auto& decoder=live_decoder.program();auto peripheral=native_ports->peripheral();peripheral.refresh=refresh;
        const auto& log=native_ports->log();
        q::SelectionApi selection{&boundary,Boundary::reset};q::geometry::Memory geometry_memory{nullptr,allocate,release};
        q::geometry::MeshHeap geometry_heap{geometry_memory,reallocate};
        auto& target_pid=app->target.pid;target_pid=123;app->vmm=0x12340000;
        for(auto& i:geometry_input){i.consumed=CreateEventW(nullptr,TRUE,FALSE,nullptr);require(i.consumed,"read event");}
        q::geometry::OcclusionApi occlusion{};
        const auto& tail=native_ports->tail();
        n::business_owner::Services ports{memory,decoder,tasks,peripheral,log,no_plain,services.notices,
            selection,geometry_memory,services.files,".",services.messages,nullptr,occlusion,tail,shutdown,&live_decoder};
        auto owned_assembly=std::make_unique<n::business_owner::Assembly>(*business,*app,globals,ports);
        auto& assembly=*owned_assembly;
        // Explicit decoded local inputs, not a DMA model. Exercise the actual
        // task6 writer and BOTH production draw consumers of291B97. Keep one
        // ActorFrameContext across transitions to catch cached/duplicate state.
        {
            auto& o=*business;auto& a=*app;
            const auto saved_reads=o.reads;const auto saved_options=a.configuration.storage.values;
            const auto saved_identity=o.identity;const auto saved_cache=o.identity_cache;
            const auto saved_mode=o.tasks.object.mode_selector;
            const auto saved_draw=o.actor_draw;const auto saved_aim=o.actor_aim;
            const auto saved_item=o.item_draw;const auto saved_overlay=o.actor_overlay;
            const auto saved_valid=o.actor_selected_valid;const auto saved_rank=rank_blocked;
            const auto saved_writer=a.frames.writer;
            rank_blocked=1; // distinct287681; skips labels, never the291B97 traversal
            auto& actor=o.actors.buckets[0];const auto saved_actor=actor;actor={};actor.active=1;
            const auto field=[&]<class T>(std::size_t offset,T value){
                std::memcpy(reinterpret_cast<std::uint8_t*>(&actor)+offset,&value,sizeof(value));
            };
            field(0x89,std::uint8_t{1});field(0x1e,std::uint8_t{1});
            field(0x1a8,10.f);field(0x250,20.f);field(0x368,10000.f);
            field(0x374,250.f);field(0x378,150.f);field(0x698,50.f);
            a.configuration.storage.values[0x2a61da-0x2a60e0]=1;
            const std::int16_t maximum_distance=200;
            std::memcpy(a.configuration.storage.values.data()+0x2a61c0-0x2a60e0,&maximum_distance,2);
            o.actor_overlay={0xff123456u,0xff123456u,0xff123456u,0xff123456u,1.f,1.f,1.f};
            std::array<std::uint8_t,256> commands{};
            a.frames.writer={commands.data(),commands.data()+commands.size(),&a.frames.writer.cursor};
            n::object_task_reset::reset(o.identity_cache,o.tasks,o.reads,reset_memory);
            o.identity.restrict_mode=1;o.identity_cache.phase=1;
            auto actor_context=assembly.actor_frame_context();
            const auto identity=[&](const char16_t* text){
                const auto count=std::char_traits<char16_t>::length(text)+1;
                require(count<=o.identity_cache.text_capacity,"declared decoded identity capacity");
                std::memcpy(o.identity_cache.text,text,count*2);o.identity.text.count=static_cast<std::int32_t>(count);
                o.identity_cache.phase=1;assembly.read_tasks().consume(6);
            };
            const auto draws=[&](bool suppressed){
                q::draw_actor_frame(actor_context);
                require(o.actor_draw.nearby_count==(suppressed?0u:1u),"actual actor traversal follows canonical291B97");
                a.frames.writer.cursor=commands.data();commands.fill(0);
                const auto route=assembly.actor_overlay_stage();
                require(route==(suppressed?q::ActorOverlayRoute::suppressed:q::ActorOverlayRoute::warnings),
                    "production overlay stage follows canonical291B97");
                require(suppressed?a.frames.writer.cursor==commands.data():
                    (a.frames.writer.cursor>commands.data()&&commands[0]==7),"suppression changes actual box command emission");
            };
            identity(u"match.bro.custom.canonical");
            require(o.tasks.object.mode_selector==5&&o.reads.chains.blocked==1,"actual identity writer restricts custom match");draws(true);
            identity(u"match.bro.trainingroom.canonical");
            require(o.tasks.object.mode_selector==1&&o.reads.chains.blocked==0,"actual identity writer allows training match");draws(false);
            identity(u"match.bro.custom.canonical");draws(true);
            o.reads.time.milliseconds=2001;
            require(!assembly.read_tasks().begin(6)&&!o.reads.chains.blocked,"actual expiry writer clears291B97");draws(false);
            o.reads.entity.immediate=1;q::draw_actor_frame(actor_context);
            require(!o.actor_draw.nearby_count&&assembly.actor_overlay_stage()==q::ActorOverlayRoute::immediate,
                "original immediate gate remains before suppression");
            for(void* data:{static_cast<void*>(o.identity_cache.large),static_cast<void*>(o.identity_cache.first),
                static_cast<void*>(o.identity_cache.second),static_cast<void*>(o.identity_cache.text)})release(nullptr,data);
            actor=saved_actor;o.reads=saved_reads;a.configuration.storage.values=saved_options;
            o.identity=saved_identity;o.identity_cache=saved_cache;o.tasks.object.mode_selector=saved_mode;
            o.actor_draw=saved_draw;o.actor_aim=saved_aim;o.item_draw=saved_item;o.actor_overlay=saved_overlay;
            o.actor_selected_valid=saved_valid;rank_blocked=saved_rank;a.frames.writer=saved_writer;
        }
        memory.operations[0].initialize=main_initialize;memory.operations[0].close=main_close;
        business->batch.count=7;app->vmm=0;
        require(!assembly.initialize_main_scatter()&&!main_scatter.calls,"missing VMM cannot create main scatter");
        app->vmm=0x12340000;
        app->target.pid=0;
        require(!assembly.initialize_main_scatter()&&!main_scatter.calls,"missing selected PID cannot initialize main scatter");
        app->target.pid=123;
        require(!assembly.initialize_main_scatter()&&main_scatter.calls==1&&!business->batch.scatter.handle,"failed original initialization remains failed");
        require(business->batch.count==7&&!app->initialization.local_ready.load()&&!app->session.pacing.active.load(),"scatter failure does not publish readiness or reset unrelated count");
        main_scatter.accept=true;
        require(assembly.initialize_main_scatter()&&main_scatter.live,"main scatter acquired by actual assembly");
        require(app->target.pid==123,"raw selected process identity remains unflagged");
        bool duplicate_rejected=false;try{assembly.initialize_main_scatter();}catch(const std::logic_error&){duplicate_rejected=true;}
        require(duplicate_rejected&&main_scatter.calls==2,"duplicate cannot leak live scatter");
        assembly.close_main_scatter();assembly.close_main_scatter();
        require(main_scatter.closed==1&&!business->batch.scatter.handle&&business->batch.count==7,"close once and preserve original count semantics");
        require(assembly.initialize_main_scatter()&&main_scatter.live,"main scatter restart");
        require(!app->initialization.local_ready.load()&&!app->session.pacing.active.load(),"successful scatter is not application readiness");
        memory.operations[0].initialize=geometry_initialize;memory.operations[0].close=geometry_close;
        require(business->object.selector_option_source==&app->configuration.storage.values[0x2a6134-0x2a60e0],"canonical config selector binding");
        require(business->consume.damage_options==&app->configuration.storage.values[0x2a62be - 0x2a60e0],"canonical damage options binding");
        business->actor.selected_address=0xdead;business->actor.me_hash=0xdead;
        business->actor.names=0xdead;business->actor.name_count=99;
        n::business_owner::FrameProducer frame_producer{assembly,{refresh,nullptr}};
        n::render_runtime::Boundaries producer_boundary{};frame_producer.bind(producer_boundary);
        require(producer_boundary.user==&frame_producer&&producer_boundary.produce54a28,"renderer callback bound to actual frame owner");
        n::business_owner::FrameDispatch dispatch(app->session.pacing.active);
        dispatch.bind(producer_boundary);
        {auto selected=dispatch.quiesce();selected.select(&frame_producer);}
        app->session.pacing.active.store(1);
        bool active_rejected=false;try{auto selected=dispatch.quiesce();}catch(const std::logic_error&){active_rejected=true;}
        require(active_rejected,"quiescence cannot invent inactive state");
        bool retirement_rejected=false;try{assembly.retire_target();}catch(const std::logic_error&){retirement_rejected=true;}
        require(retirement_rejected&&main_scatter.live,"active target cannot release main scatter");
        app->session.pacing.active.store(0);
        bool retirement_drained=false;
        const auto producer_system=n::producer::windows_system(producer_boundary.user,no_clock,producer_boundary.produce54a28);
        const auto frame_event=CreateEventW(nullptr,FALSE,FALSE,nullptr);require(frame_event,"real frame-completion event");
        n::object_names::Entry radar_world{};
        const auto radar_generations=[&]{std::uint64_t sum=0;for(const auto& f:app->radar.frames)sum+=f.generation;return sum;};
        const auto wait_radar_control=[&]{
            const auto start=GetTickCount64();
            while(InterlockedCompareExchange64(&app->radar.operation,0,0)){
                require(GetTickCount64()-start<8000,"bounded actual radar control");Sleep(2);
            }
        };
        if(radar_test){
            require(std::filesystem::is_directory(radar_output),"existing owned radar output");
            const auto port=std::strtoul(argv[2],nullptr,10);require(port>0&&port<=65535,"loopback port");
            char digits[6]{};std::snprintf(digits,sizeof(digits),"%lu",port);
            for(std::size_t i=0;i<6;++i)app->radar.port[i]=static_cast<char16_t>(digits[i]);
            app->web_radar_runtime().initialize();app->web_radar_runtime().toggle();wait_radar_control();
            require(app->radar.connected&&app->radar.status==4,"original HTTP ACK establishes radar");
            require(app->radar_owner_shared(),"radar reads canonical2E8203, not a separate activity byte");
            // Explicit decoded map input, not a game/DMA fixture. The actual
            // main frame remains in its no-world read route (no camera/root).
            static constexpr char map_name[]="FrameIntegrationMap";
            radar_world.reserved_08=100000;radar_world.name=u"FrameIntegrationMap";
            radar_world.secondary_name=reinterpret_cast<const char16_t*>(map_name);
            business->mode1_names.first=&radar_world;
        }
        const auto step=[&](std::int64_t now,std::uint32_t query,bool menu,bool disabled,bool expect_cleanup){
            // Explicit active-frame input. The real consumer now reads this
            // same owner and sees the cleanup path's actual inactive store.
            app->session.pacing.active.store(1,std::memory_order_seq_cst);
            const auto radar_before=radar_generations();const auto radar_last=business->radar_producer.last;
            if(radar_test)business->world.outer.center[0]=static_cast<float>(now);
            // Explicit no-peripheral-read input: the keyboard was polled at
            // this exact frame tick. The producer still writes the canonical
            // clocks itself; do not restore the old fast_ticks=0 test shortcut.
            app->peripheral.last=now*10000;
            business->schedule.pending.fill(1);business->schedule.requested_at.fill(now);
            app->interaction.shown=menu;app->target.flags=query; // original shared 28F070
            business->hotkeys.esp_hidden=disabled; //287687, not render draw_flag287684
            business->profile.current=73;business->profile.active=1;business->profile.stable_since=19;
            business->sharing.selected_identifier=31;business->sharing.selection_committed=1;business->sharing.selected_since=28;
            if(expect_cleanup){
                auto& life=business->geometry_lifecycle;
                ++target_pid;business->basic.world.backup[0]=0x100000+0x10000*cleanup_routes;business->tasks.world.count=1;
                business->tasks.world.valid=0xa1;auto& pub=business->geometry;pub.ready=0xb2;
                pub.enabled=pub.allow_static=pub.allow_dynamic=1;pub.world=0x500000;pub.option=0x1234;
                for(unsigned j=0;j<2;++j){auto& i=geometry_input[j];i.pid=target_pid;
                    i.address=business->basic.world.backup[0]+0x2450+j*48;require(ResetEvent(i.consumed),"reset read event");}
                require(assembly.start_geometry(target_pid,geometry_heap),"real recovered geometry startup");
                require(assembly.geometry_runtime()->roots_alias(business->basic.world.backup,business->tasks.world.count),"canonical roots identity");
                for(unsigned j=0;j<2;++j){require(GetThreadId(life.workers[j])!=0,"real worker not event");
                    require(WaitForSingleObject(geometry_input[j].consumed,8000)==WAIT_OBJECT_0,"live original reader consumed descriptor");}
                require(life.device&&business->scenes.scenes[0]&&business->scenes.scenes[1],"native Embree owners");
                business->hotkeys.aim_enabled=0;business->hotkeys.battle_mode=1;app->peripheral.read_flag05=1;
                app->session.pacing.active.store(1);app->peripheral.mode=1; // standalone copy must never drive live consumers
                app->status.primary[0]=u'P';app->status.primary[1]=0;
                require(WaitForSingleObject(app->initialization.event,0)==WAIT_TIMEOUT,"initialization event starts unsignaled");
            }
            const auto sequence=app->frames.sequence;const auto resets=boundary.resets;
            const auto calls=boundary.refreshes.size();const auto previous=business->entry().last_refresh;
            const auto published=app->timing.sequence.load();
            business->object.decoder_available=0xbad;
            app->settings.producer_mode=1;app->settings.mode=1;
            app->session.pacing.active.store(1);app->session.clock.now=now*10000;
            const auto sampled=n::render_runtime::sample_producer_inputs(app->render_owners());
            require(sampled.business_mode==1&&sampled.frame_now==now*10000,"actual renderer samples28EFF3 and canonical clock, not game_type");
            const bool delayed_cleanup=expect_cleanup&&cleanup_routes==12;
            if(delayed_cleanup){
                boundary.reset_entered=CreateEventW(nullptr,TRUE,FALSE,nullptr);
                boundary.reset_release=CreateEventW(nullptr,TRUE,FALSE,nullptr);
                const auto selecting=CreateEventW(nullptr,TRUE,FALSE,nullptr);
                const auto selected=CreateEventW(nullptr,TRUE,FALSE,nullptr);
                require(boundary.reset_entered&&boundary.reset_release&&selecting&&selected,"lifetime test events");
                std::exception_ptr frame_error,selection_error;
                std::thread worker([&]{try{n::producer::step(app->timing,sampled,frame_event,producer_system);}catch(...){frame_error=std::current_exception();}});
                require(WaitForSingleObject(boundary.reset_entered,8000)==WAIT_OBJECT_0,"real cleanup reached post-event reset");
                require(WaitForSingleObject(app->initialization.event,0)==WAIT_OBJECT_0,"main waiter can wake before callback return");
                require(!app->session.pacing.active.load()&&business->sharing.selected_identifier==31,"inactive but actual sharing reset still pending");
                require(app->timing.sequence.load()==published,"producer has not published completion before callback return");
                std::thread selector([&]{try{
                    SetEvent(selecting);auto selection_guard=dispatch.quiesce();
                    require(!business->sharing.selected_identifier,"quiescent guard drains actual sharing reset");
                    memory.operations[0].close=main_close;
                    assembly.retire_target();selection_guard.select(nullptr);
                    require(!assembly.geometry_runtime()&&!main_scatter.live,"retirement releases closed geometry owner and main scatter");
                    selection_guard.select(&frame_producer);retirement_drained=true;
                    SetEvent(selected);
                }catch(...){selection_error=std::current_exception();SetEvent(selected);}});
                require(WaitForSingleObject(selecting,8000)==WAIT_OBJECT_0,"selection thread entered");
                const bool blocked=WaitForSingleObject(selected,50)==WAIT_TIMEOUT;
                SetEvent(boundary.reset_release);worker.join();selector.join();
                if(frame_error)std::rethrow_exception(frame_error);
                if(selection_error)std::rethrow_exception(selection_error);
                require(blocked&&retirement_drained,"event wake does not allow premature target destruction");
                for(const auto event:{boundary.reset_entered,boundary.reset_release,selecting,selected})require(CloseHandle(event),"lifetime test handle cleanup");
                boundary.reset_entered=boundary.reset_release=nullptr;
            }else n::producer::step(app->timing,sampled,frame_event,producer_system);
            ++frames;
            require(business->object.decoder_available==0&&!decoder.ready
                &&live_decoder.status().error==n::pointer_transform::Error::binding,
                "real frame invalidates decoder when no target is selected");
            require(business->reads.time.milliseconds==now&&business->reads.time.fast_ticks==now*10000,"producer clock reaches actual read owner before business callback");
            require(app->timing.sequence.load()==published+1,"producer publishes after real business callback");
            const bool expect_radar=radar_test&&app->radar.connected&&!expect_cleanup&&now-radar_last>15;
            require(radar_generations()==radar_before+unsigned(expect_radar),"main frame radar connection/cadence/cleanup gates");
            require(business->radar_producer.last==(expect_radar?now:radar_last),"canonical radar timestamp");
            if(expect_radar){
                ++radar_published;
                const auto& packet=*business->radar_producer.current;
                const auto base=radar_output/std::to_string(radar_published);
                {std::ofstream expected(base.string()+".expected",std::ios::binary);
                    expected.write(packet.data,static_cast<std::streamsize>(packet.size));require(bool(expected),"write published bytes");}
                const auto start=GetTickCount64();
                while(!std::filesystem::exists(base.string()+".received")){
                    require(GetTickCount64()-start<5000,"main frame bytes reached actual HTTP receiver");Sleep(2);
                }
            }
            require(WaitForSingleObject(frame_event,0)==WAIT_OBJECT_0&&WaitForSingleObject(frame_event,0)==WAIT_TIMEOUT,"producer signals completion once");
            require(business->batch.count==0,"no-world unexpectedly requested memory");
            require(boundary.refreshes[calls]==0x2001100000000000ULL,"per-frame refresh");
            const bool periodic=now-previous>667;
            require(boundary.refreshes.size()-calls==(periodic?2u:1u),"refresh interval count");
            if(periodic)require(boundary.refreshes.back()==0x2001000400000000ULL&&business->entry().last_refresh==now,"periodic refresh");
            if(expect_cleanup){
                ++cleanup_routes;
                require(app->frames.sequence==sequence+1&&app->frames.active->lock.load()==0,"cleanup submit releases draw lock");
                require(boundary.resets==resets+1&&business->profile.current==0&&!business->profile.active&&business->profile.stable_since==0,"cleanup profile and sharing");
                require(!business->sharing.selected_identifier&&!business->sharing.selection_committed&&!business->sharing.selected_since,"cleanup actual sharing state");
                require(app->status.primary[0]==u'P',"cleanup must not replace primary status");
                const auto text=n::business_owner::detail::exiting_text[app->settings.language_id];
                require(std::u16string(app->status.secondary)==text&&app->status.secondary_enabled,"original language secondary text");
                require(app->status.secondary_bytes==std::char_traits<char16_t>::length(text)*2+2,"secondary byte size");
                require(!app->session.pacing.active.load()&&!app->peripheral.mode_value()&&app->peripheral.mode==1,"canonical active versus stale standalone alias");
                require(business->hotkeys.aim_enabled&&!business->hotkeys.battle_mode&&!business->hotkeys.esp_hidden&&!app->peripheral.read_flag05,"cleanup control flags");
                require(!business->tasks.world.valid&&!business->geometry.ready&&!business->geometry_lifecycle.stop_requested&&!business->geometry_lifecycle.device,"geometry shutdown state");
                for(auto h:business->geometry_lifecycle.workers)require(!h,"worker handle clear");
                if(!delayed_cleanup)require(WaitForSingleObject(app->initialization.event,0)==WAIT_OBJECT_0,"shared auto-reset cleanup event");
                require(WaitForSingleObject(app->initialization.event,0)==WAIT_TIMEOUT,"shared auto-reset event consumed exactly once");
            }else{
                ++submissions;
                require(app->frames.sequence==sequence+1&&app->frames.active->sequence==sequence+1,"exactly one submission");
                require(app->frames.active->lock.load()==0&&app->frames.active->data[0]==0,"draw release and terminator");
                require(app->frames.enabled==!disabled,"draw enable alias");
                require(boundary.resets==resets+1,"real sharing reset call");
                require(business->profile.current==0&&business->profile.stable_since==0&&business->profile.active==0,"profile reset");
                require(business->sharing.selected_identifier==0&&business->sharing.selected_since==0&&!business->sharing.selection_committed,"sharing reset consumer");
                require(business->entry().selected==nullptr&&business->entry().selected_identity==0x7ffffffe,"canonical entry selection");
                if(menu)require(app->status.secondary_enabled&&app->status.secondary_bytes>2,"real diagnostic formatter");
            }
        };
        mode=0;step(100,0,false,false,false);mode=2;step(667,0,true,false,false);
        mode=1;step(668,0,false,true,false);mode=255;step(669,1,false,false,false);
        constexpr std::array<std::uint32_t,4> exits{4u,8u,32u,0x02000000u};
        for(unsigned language=0;language<13;++language){app->settings.language_id=language;step(670,exits[language%4],false,language%2,true);}
        boundary.refresh_result=false;const auto failed=boundary.failed_refreshes;
        step(2000,0,true,false,false);
        require(boundary.failed_refreshes==failed+2,"failed refresh notices must remain observable");
        const auto submitted=app->frames.sequence;const auto reads=boundary.refreshes.size();const auto published=app->timing.sequence.load();
        mode=1;
        for(const auto input:{n::producer::Inputs{1,0,1,30000000},n::producer::Inputs{1,1,2,40000000}}){
            app->settings.producer_mode=input.producer_mode;app->settings.mode=input.business_mode;
            app->session.pacing.active.store(input.active);app->session.clock.now=input.frame_now;
            n::producer::step(app->timing,n::render_runtime::sample_producer_inputs(app->render_owners()),frame_event,producer_system);
            require(WaitForSingleObject(frame_event,0)==WAIT_OBJECT_0,"inactive producer completion");
        }
        require(app->frames.sequence==submitted&&boundary.refreshes.size()==reads,"inactive or other-mode producer does not execute business frame");
        require(app->timing.sequence.load()==published+2,"inactive producer still publishes original timing sequence");
        if(radar_test){
            require(radar_published==3&&radar_generations()==3,"three real main-frame radar publications");
            app->session.pacing.active.store(0,std::memory_order_seq_cst);
            {std::ofstream request(radar_output/"inactive.requested");request<<"canonical2E8203=0\n";}
            const auto deadline=GetTickCount64()+5000;
            while(!std::filesystem::exists(radar_output/"inactive.received")){
                require(GetTickCount64()<deadline,"radar must observe canonical inactive transition");Sleep(2);
            }
            app->web_radar_runtime().toggle();wait_radar_control();
            require(!app->radar.connected&&app->radar.status==1,"actual radar worker disconnect");
            step(2020,0,false,false,false);
            require(radar_published==3&&radar_generations()==3,"disconnected real main frame must not publish");
            for(auto& f:app->radar.frames){std::free(f.data);f.data=nullptr;}
            require(CloseHandle(reinterpret_cast<HANDLE>(app->radar.event)),"close radar event");
            business->mode1_names.first=&business->mode1_names.sentinel;
        }
        require(CloseHandle(frame_event),"close frame completion event");
        for(const auto& frame:app->frames.frames)require(frame.lock.load()==0,"remaining frame lock");
        require(initialized==cleanup_routes*2&&closed==initialized,"all scatter owners closed");
        app->session.pacing.active.store(0);
        {auto selected=dispatch.quiesce();assembly.retire_target();selected.select(nullptr);}
        require(retirement_drained,"post-event target retirement exercised");
        require(!main_scatter.live&&main_scatter.closed==2&&!business->batch.scatter.handle,"final main scatter owner closed");
        require(business->actor.selected_address==0xdead&&business->actor.me_hash==0xdead&&business->actor.names==0xdead&&business->actor.name_count==99,"mainline does not refresh duplicate actor globals");
        for(auto& i:geometry_input){require(!i.live&&i.reads>=cleanup_routes,"both workers consumed every restart");require(CloseHandle(i.consumed),"close input event");}
        services.memory.release(services.memory.user,business->actors.buckets);business->actors.buckets=nullptr;
        services.memory.release(services.memory.user,business->mode1_names.buckets);business->mode1_names.buckets=nullptr;
        require(app->notices.allocated>=2,"real ConfigSet-failure notifications reached canonical queue");
        for(auto& entry:app->notices.entries)if(entry.text)services.notices.release(services.notices.context,entry.text);
        owned_assembly.reset();native_ports.reset();app.reset();require(!RegDeleteTreeA(HKEY_CURRENT_USER,subkey.c_str()),"test registry cleanup");
        std::cout<<"{\"scope\":\"actual producer step to renderer business callback to advance_frame,geometry workers and cleanup;explicit descriptor bytes,not rendered GUI/DMA/game/full application\",\"checks\":"<<checks<<",\"frames\":"<<frames<<",\"submissions\":"<<submissions<<",\"cleanup_routes\":"<<cleanup_routes<<",\"real_threads\":"<<initialized<<",\"refreshes\":"<<boundary.refreshes.size()<<",\"radar_publications\":"<<radar_published<<",\"pass\":true}\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"frame consumer failed: "<<e.what()<<'\n';return 1;}
}
