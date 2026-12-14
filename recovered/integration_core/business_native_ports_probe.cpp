// EB2 native output consumer. Declared target tokens are used only to inspect
// binding identity, never passed into a memory operation. No DMA/game model.
#include "../business_owner/native_ports.hpp"
#include "../startup_local/build_identity.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include <bit>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace n=neptune;
namespace {
unsigned checks=0,notifications=0;
void require(bool ok,const char* message){++checks;if(!ok)throw std::runtime_error(message);}
std::uint64_t pointer(const void* p){return reinterpret_cast<std::uintptr_t>(p);}
template<class Action>void notice(n::application::Owner& app,const char16_t* expected,Action action){
    const auto index=app.notices.next;action();const auto& entry=app.notices.entries[index];
    require(app.notices.next==(index+1)%20&&entry.text,"real notification inserted");
    require(std::u16string(entry.text)==expected,"exact notification text");
    require(entry.bytes==(std::u16string(expected).size()+1)*2,"exact UTF16 byte count");
    require(!entry.pending&&entry.time==std::uint64_t(app.session.clock.now),"canonical pending and clock sources");++notifications;
}
struct LockInput {const n::ui::Synchronization* lock;HANDLE entered;};
DWORD WINAPI use_lock(void* user){auto& s=*static_cast<LockInput*>(user);s.lock->enter(s.lock->user);SetEvent(s.entered);s.lock->leave(s.lock->user);return 0;}
void no_fast(std::uint32_t){throw std::runtime_error("unexpected catalog capacity failure");}
struct ReadRequests {
    std::vector<std::pair<std::uint64_t,std::uint32_t>> values;
    static std::int32_t prepare(n::memory::Handle handle,std::uint64_t address,std::uint32_t size,void*,std::uint32_t*){
        reinterpret_cast<ReadRequests*>(handle)->values.emplace_back(address,size);return 1;
    }
};
}
int main(int argc,char** argv){try{
    require(argc==5,"normal|terminate output-directory original-vmm-directory original-embree-directory");
    char host[256]{};DWORD count=sizeof(host);require(GetComputerNameA(host,&count)&&std::string(host)=="PC-20260922EB2","EB2 only");
    const std::string mode=argv[1];const std::filesystem::path output=argv[2];
    require(std::filesystem::is_directory(output),"existing private output directory");
    const auto key="Software\\NeptuneRecoveryTests\\NativePorts-"+std::to_string(GetCurrentProcessId());
    const std::array<std::uint8_t,16> unused_iv{}; // no device encryption operation in this test
    n::application::NativeServices platform(output.string(),"business_native_ports_probe.exe",unused_iv,{HKEY_CURRENT_USER,key,key+"\\Microsoft"});
    const auto native=platform.services();
    std::uint8_t mode_flag=0,draw=0,timing=0,escape=0,rank=0;
    std::uint32_t blocker=0;float x=0,y=0;std::uint16_t previous=0;
    n::business_owner::Globals globals{mode_flag,draw,blocker,x,y,timing,escape,previous,rank};
    auto business=std::make_unique<n::business_owner::Owner>();
    auto app=std::make_unique<n::application::Owner>(native,business->application_bindings(globals),output.string());platform.bind(*app);
    bool rejected=false;try{n::business_owner::NativePorts early(platform,*app,*business,output.string());}catch(const std::logic_error&){rejected=true;}
    require(rejected,"uninitialized identity lock is not accepted");
    business->local.initialize({native.memory.user,native.memory.allocate,native.memory.release});
    auto ports=std::make_unique<n::business_owner::NativePorts>(platform,*app,*business,output.string());
    if(mode=="terminate"){
        std::ofstream(output/"entered.txt")<<"canonical peripheral CAA4 callback";
        ports->peripheral().terminate(ports->peripheral().user);
        throw std::runtime_error("canonical terminal callback returned");
    }
    require(mode=="normal","known mode");
    rejected=false;try{ports->services();}catch(const std::logic_error&){rejected=true;}require(rejected,"unbound services are not successful ports");
    require(app->initialize_local()==n::startup_local::FontStatus::ready,"native font startup");
    app->settings.language_id=1;app->settings.popup_notifications=0;app->session.clock.now=123456789;
    const auto& w=ports->world_notice();notice(*app,u"worlds=-1",[&]{w.publish(w.user,u"worlds=%d",-1);});
    const auto& d=ports->diagnostic_notice();
    notice(*app,u"Role: 7 not in range [1, 2]!",[&]{d.publish(d.user,u"Role: %d not in range [%d, %d]!",3,7,1,2);});
    notice(*app,u"ObjectType : 7 CharacterId zero",[&]{d.publish(d.user,u"ObjectType : %d CharacterId zero",1,7,0,0);});
    const auto& id=ports->identity_notice();notice(*app,u"matchid invalid: fixture",[&]{id.publish(id.user,n::identity_task_stages::invalid_message(),u"fixture");});
    notice(*app,u"matchid unknown type: fixture",[&]{id.publish(id.user,n::identity_task_stages::unknown_message(),u"fixture");});
    const auto& advanced=ports->identity_advance_notice();
    const char16_t* expected[]={u"AccountId: fixture",u"PartnerLevel: 9 not in range [0, 2]!",u"Observer begin : fixture!",
        u"ObserverAuthorityType::AfterDeath : fixture!",u"ObserverAuthorityType::AfterExtermination : fixture!",
        u"ObserverAuthorityType: 9 not in range [0, 4]!",u"TeamNumber: 9 not in range [0, 200]!"};
    for(unsigned i=0;i<7;++i)notice(*app,expected[i],[&]{advanced.diagnostic(advanced.user,static_cast<n::identity_task_advance::Diagnostic>(i),u"fixture",9);});
    const auto& aux=ports->auxiliary_notice();notice(*app,u"PS not found: PS=ABCDEF1234 CID=-1",[&]{aux.publish(aux.user,n::auxiliary_task_advance::missing_identity_message(),0xabcdef1234ull,0xffffffffu);});
    const auto& peripheral=ports->peripheral();
    notice(*app,u"Countdown 3",[&]{peripheral.notice(peripheral.user,u"Countdown %d",3);});
    notice(*app,u"Error in dma_config_set fOption:7",[&]{peripheral.refresh.failed_notice(peripheral.refresh.user,7);});
    const auto& log=ports->log();using K=n::business_read_cycle::ArgumentKind;
    n::business_read_cycle::LogArgument kill[]={{K::integer,0xffffffffu},{K::real,std::bit_cast<std::uint64_t>(1.25)},{K::text8,pointer("Vector")}};
    notice(*app,u"[Kill] Id -1 Damage 1.25 Weapon Vector",[&]{log.emit(log.user,n::business_read_cycle::log_format(0x1740f0),kill,3);});
    const auto before_narrow=app->notices.next;
    log.emit(log.user,n::business_read_cycle::log_format(0x174138),kill,3);
    require(app->notices.next==before_narrow,"ANSI log is not a notification");
    platform.diagnostics().finish();std::ifstream logged(platform.diagnostics().path(),std::ios::binary);std::string line;
    require(bool(std::getline(logged,line))&&line.substr(15)=="[Kill] Id -1 Damage 1.25 Weapon Vector","actual narrow file consumer bytes");
    require(!std::getline(logged,line),"identity events did not leak into the separate file log");
    n::identity_task_advance::Appearance appearance{};appearance.key=0xabcd;
    std::strcpy(appearance.name.data(),"Player");std::strcpy(appearance.account.data(),"account.test");std::strcpy(appearance.clan.data(),"CL");
    for(unsigned i=0;i<15;++i)appearance.values[i]=i+1;
    appearance.values[0]=-1;appearance.damage=12.5;
    advanced.appeared(advanced.user,appearance);
    const auto first=ports->events().snapshot();
    require(first[0]=="EagleEye_Appear|PS:0000ABCD|Name:Player|AccountId:account.test|Clan:CL|PlayerId:-1|Team:2|Squad:3|Ping:4|Damage:12.5|Kills:5|Tier:6|Level:7|Rep:8|Partner:9|Platform:10|Inactive:11|Killed:12|IsABot:13|IsSpectator:14|OnlySpectator:15","all original appearance fields and order");
    ports->events().emit("",nullptr);require(ports->events().snapshot()==first,"zero-length event leaves ring unchanged");
    for(unsigned i=0;i<10;++i)advanced.disappeared(advanced.user,i);
    const auto wrapped=ports->events().snapshot();require(wrapped[0]=="EagleEye_Disappear|PS:00000009"&&wrapped[1]=="EagleEye_Disappear|PS:00000000"&&wrapped[9]=="EagleEye_Disappear|PS:00000008","ten-slot replacement and wrapping");
    require(app->notices.next==before_narrow,"event ring is distinct from notification queue");
    n::font::create_groups(app->session.groups,native.memory);app->session.fonts.groups=app->session.groups;
    require(n::font::create_raster(app->session.raster,app->font.bytes.data(),static_cast<std::uint32_t>(app->font.bytes.size()),native.memory)==0,"real system font tables");app->session.fonts.font=app->session.raster;
    const auto& tail=ports->tail();require(tail.measure(tail.user,20.f,u"ABC",0,true)==60.f,"original lookup-only missing-group measure");
    auto* group=n::font::find_group(app->session.fonts,20.f,false);
    float expected_width=0;for(unsigned i=0;i<3;++i)expected_width+=group->vertical.ascender;
    require(tail.measure(tail.user,20.f,u"ABC",0,true)==expected_width,"canonical actual font metrics consumer");
    require(tail.flags_lock.user==&business->local.identity_lock&&tail.memory.user==native.memory.user&&tail.memory.allocate==native.memory.allocate,"canonical identity lock and memory view");
    HANDLE entered=CreateEventW(nullptr,TRUE,FALSE,nullptr);require(entered,"identity lock observation event");
    LockInput input{&tail.flags_lock,entered};tail.flags_lock.enter(tail.flags_lock.user);
    HANDLE worker=CreateThread(nullptr,0,use_lock,&input,0,nullptr);require(worker,"real identity lock consumer thread");
    require(WaitForSingleObject(entered,80)==WAIT_TIMEOUT,"consumer really blocked by canonical lock");
    tail.flags_lock.leave(tail.flags_lock.user);require(WaitForSingleObject(worker,3000)==WAIT_OBJECT_0&&WaitForSingleObject(entered,0)==WAIT_OBJECT_0,"identity lock consumer released");CloseHandle(worker);CloseHandle(entered);
    n::ui::frame::PointI point{};require(tail.cursor(tail.user,&point),"actual guest GetCursorPos");
    business->sharing.selected_identifier=42;business->sharing.selection_committed=1;
    ports->selection().reset_sharing(ports->selection().user);require(!business->sharing.selected_identifier&&!business->sharing.selection_committed,"actual local sharing reset");
    business->sharing.active_identifier=11;rejected=false;try{ports->selection().reset_sharing(ports->selection().user);}catch(const std::logic_error&){rejected=true;}
    require(rejected&&business->sharing.active_identifier==11,"active remote producer is not silently cleared");business->sharing.active_identifier=0;
    // Bind real exported APIs without executing a read against test tokens.
    require(n::vmm_runtime::load_checked(std::filesystem::path(argv[3]).c_str()).ready,"original LeechCore/VMM");
    require(n::embree_runtime::load_checked(argv[4]).ready,"original Embree");
    n::object_names::reset(business->mode1_names,n::object_names::Variant::mode1,native.memory);
    n::object_catalog::State catalog_state{};n::object_catalog::Remote remote{};remote.fail_fast=no_fast;
    n::read_task_tables::Memory catalog_memory{native.memory.user,native.memory.allocate,nullptr};
    n::classification_tables::Catalog catalog{{business->mode1_names,catalog_state},remote,catalog_memory};
    n::pointer_transform::VmmApi decoder_api{};require(n::pointer_transform::bind_vmm_api(decoder_api),"real decoder API binding");
    n::pointer_transform::VmmDecoder decoder(app->target_view(),decoder_api);
    rejected=false;try{ports->bind_original(catalog,decoder);}catch(const std::logic_error&){rejected=true;}require(rejected,"missing selected instance rejected");
    app->vmm=0x13570000;app->target.pid=404;app->target.eprocess=0xffff800000004000ull;
    app->target.creation_time=123;app->target.image_base=0x7ff600000000ull;
    remote.vmm=app->vmm;remote.pid=app->target.pid;
    remote.read=n::vmm_runtime::exports().get<decltype(remote.read)>(n::vmm_runtime::Export::VMMDLL_MemReadEx);
    n::render_options::set_optimization(app->options,1);
    ports->bind_original(catalog,decoder);const auto bound=ports->services();
    require(&bound.decoder==&decoder.program()&&bound.live_decoder==&decoder,"one decoder program owner");
    require(bound.tasks.world_notice.publish&&bound.tasks.identity_advance_notice.appeared&&bound.log.emit,"no empty output ports");
    require(bound.memory.optimization==1&&bound.memory.operations[0].initialize&&!bound.memory.operations[1].initialize,"original standard scatter fallback retained");
    require(bound.memory.optimization_user==&app->options&&bound.memory.read_optimization,"production memory consumes the canonical menu option");
    n::memory::Scatter mode_only{0x1234,0,1}; // No API call: original custom convert is absent.
    n::render_options::set_optimization(app->options,0);
    n::memory::update_mode(&mode_only,bound.memory);
    require(!mode_only.requested_kind&&bound.memory.current_optimization()==0,"existing business scatter sees option disabled after binding");
    n::render_options::set_optimization(app->options,1);
    n::memory::update_mode(&mode_only,bound.memory);
    require(mode_only.requested_kind==1&&mode_only.kind==0,"menu re-enable preserves actual standard fallback");
    require(bound.plain_read==n::vmm_runtime::exports().get<decltype(bound.plain_read)>(n::vmm_runtime::Export::VMMDLL_MemRead),"actual plain read export");
    require(bound.intersect&&bound.occlusion.one&&bound.geometry_shutdown.release_scene&&ports->frame_inputs().transform,"actual Embree output ports");
    require(ports->frame_inputs().refresh.vmm==app->vmm&&&bound.tail==&tail,"canonical session binding");
    n::business_owner::Assembly assembly(*business,*app,globals,bound);
    n::startup_local::Paths startup_paths;
    require(n::startup_local::query_paths(n::startup_local::windows_path_api(),startup_paths)==n::startup_local::PathStatus::ready,"actual Win32 startup paths");
    const auto reference_before=business->primary_advance.reference_name;
    const auto timestamp_before=business->primary_advance.build_timestamp;
    assembly.bind_startup_paths(startup_paths);
    require(business->primary_advance.runtime_directory==startup_paths.runtime_directory.c_str()&&business->primary_advance.executable_basename==startup_paths.executable_basename(),"task0 binds real startup paths, not test defaults");
    require(n::primary_task_advance::expected_runtime_directory(business->primary_advance.runtime_directory),"actual Windows-drive Neptune directory reaches original path predicate");
    require(business->primary_advance.reference_name==reference_before&&business->primary_advance.build_timestamp==timestamp_before&&!business->primary_advance.initialized,"path binding cannot manufacture version compatibility");
    n::startup_local::Paths matching_identity{"D:\\Neptune1111D.exe","D:",startup_paths.runtime_directory,3};
    assembly.bind_local_identity(matching_identity);
    require(std::strcmp(business->primary_advance.reference_name,"Neptune1111D.exe")==0&&business->primary_advance.build_timestamp==0x6af42b91,"offline metadata is the captured original version, not current link time");
    for(const auto stamp:{0u,0x6af42b90u,0x6af42b91u,0x6af42b92u}){
        app->image.state.timestamp=stamp;
        require(n::primary_task_advance::compatible_build(business->primary_advance)==(stamp==0x6af42b90u),"unchanged original timestamp and build-day predicate consumes local version metadata");
    }
    n::startup_local::Paths wrong_identity{"D:\\Neptune1112D.exe","D:",startup_paths.runtime_directory,3};
    assembly.bind_local_identity(wrong_identity);app->image.state.timestamp=0x6af42b90u;
    require(!n::primary_task_advance::compatible_build(business->primary_advance),"offline metadata must not self-match a different running basename");
    require(!business->primary_advance.initialized&&!app->initialization.local_ready.load(),"identity binding never publishes initialization or compatibility");
    assembly.bind_startup_paths(startup_paths);
    catalog_state.pool.root=0x7ffa12345000ull;business->primary_stage.names=0x7ffb76543000ull;
    assembly.reset_target_caches();
    require(catalog_state.pool.directory&&catalog_state.pool.pages&&business->actors.buckets,"actual target cache allocations");
    require(catalog_state.pool.root==0x7ffa12345000ull,"catalog root is preserved, not guessed from primary names");
    require(HeapSize(platform.heap(),0,catalog_state.pool.directory)==0x3c0&&HeapSize(platform.heap(),0,catalog_state.pool.pages)==0x4000,"original directory/page allocation sizes");
    for(unsigned i=0;i<120;++i)require(catalog_state.pool.directory[i]==0,"all directory entries zero");
    auto* original_pages=catalog_state.pool.pages;auto* original_buckets=business->mode1_names.buckets;
    auto* original_actors=business->actors.buckets;
    catalog_state.pool.directory[119]=0xabcd;
    catalog_state.pool.pages[1023]={0x12340000,static_cast<std::uint64_t*>(native.memory.allocate(native.memory.user,0x20c20))};
    business->mode1_names.buckets[13].valid=1;business->actors.buckets[63].active=1;
    assembly.reset_target_caches();
    require(catalog_state.pool.pages==original_pages&&business->mode1_names.buckets==original_buckets&&business->actors.buckets==original_actors,"reinitialization preserves original persistent owners");
    require(!catalog_state.pool.directory[119]&&!original_pages[1023].address&&!original_pages[1023].entries,"reinitialization clears retained page and directory");
    require(!original_buckets[13].valid&&!original_actors[63].active,"actual name and actor consumers reset together");
    require(catalog_state.pool.root==0x7ffa12345000ull&&!business->batch.scatter.handle&&!app->initialization.local_ready.load(),"cache initialization does not invent root, scatter or readiness");
    const auto saved_vmm=app->vmm;app->vmm=0;
    const auto missing_pool=assembly.discover_name_pool(0);app->vmm=saved_vmm;
    require(!missing_pool&&catalog_state.pool.root==0x7ffa12345000ull&&!app->initialization.local_ready.load(),"failed canonical target acquisition cannot publish a name pool or readiness");
    require(business->primary_stage.module_source==&app->target.image_base&&business->basic.world.module_source==&app->target.image_base,"primary and world read the canonical image base");
    require(business->primary_advance.process_timestamp_source==&app->image.state.timestamp,"version guard reads canonical 45A8 timestamp");
    require(assembly.catalog().remote.live_vmm==&app->vmm&&assembly.catalog().remote.live_pid==&app->target.pid,"catalog, bone and commit readers share target identity");
    business->primary_stage.module=0xbad0000;business->basic.world.module=0xbad1000;
    business->primary_advance.process_timestamp=0xbad;
    ReadRequests requests;n::memory::System request_api{};request_api.operations[0].prepare_read=ReadRequests::prepare;
    n::memory::Batch request_batch{};request_batch.scatter.handle=reinterpret_cast<n::memory::Handle>(&requests);
    n::frame_reads::Reader reader{request_batch,request_api};
    const std::array<std::uint64_t,5> offsets{0x140db0f8,0x142a67d0,0x1409c270,0x1409c278,0x139f3148};
    for(unsigned selected=0;selected<2;++selected){
        app->target.image_base=0x7ff600000000ull+std::uint64_t(selected)*0x1000000;
        app->target.pid=404+selected*4;app->vmm=0x13570000+selected*0x1000;
        app->image.state.timestamp=1+selected*86399;
        requests.values.clear();n::remaining_task_stages::prepare_primary(business->tasks,business->primary_stage,reader);
        n::basic_task_stages::prepare_world(business->tasks,business->basic,reader);
        require(requests.values.size()==5,"five actual task0/task1 memory preparation requests");
        for(unsigned i=0;i<5;++i)require(requests.values[i].first==app->target.image_base+offsets[i]&&requests.values[i].second==(i==3?4u:8u),"canonical base reaches the actual original offset consumer");
        require(assembly.catalog().remote.handle()==app->vmm&&assembly.catalog().remote.process()==app->target.pid,"no stale catalog handle/PID after quiescent target publication");
        auto version=business->primary_advance;version.build_timestamp=86400;version.executable_basename="Neptune0102.exe";version.reference_name="Neptune0102.exe";
        require(n::primary_task_advance::compatible_build(version)==(selected==0),"actual version predicate consumes the changed image timestamp");
    }
    require(business->primary_stage.module==0xbad0000&&business->basic.world.module==0xbad1000&&business->primary_advance.process_timestamp==0xbad,"production leaves legacy duplicate words unused");
    n::remaining_task_stages::PrimaryState isolated{};isolated.module=0x400000;
    require(isolated.image_base()==0x400000,"standalone original probe fallback preserved");
    auto context=assembly.tail_context();n::frame_tail::set_local_flag(context,0x10203040,1,0);
    const auto* flag=n::identity_task_advance::lookup_flags(business->identity_advance,0x10203040);
    require(flag&&flag->flags==1&&!business->local.requests.head,"actual local mark mutation without server submission");
    require(context.shared.local_marks_enabled&&tail.persist_marks,"local marking capability derives from actual initialized table");
    n::frame_tail::set_local_flag(context,0x20203040,2,0);
    n::frame_tail::set_local_flag(context,0x77770000,1,0);
    n::frame_tail::set_local_flag(context,0x77770000,0,0);
    // Real row-click consumer: local whitelist, clear, blacklist columns.
    n::frame_tail::Tracked row{};std::uint32_t row_id=0x10203040;std::memcpy(reinterpret_cast<std::uint8_t*>(&row),&row_id,4);
    const auto old_line=app->session.metrics.line_heights[2];auto* old_row=business->rank.visible[0];
    app->session.metrics.line_heights[2]=10.f;business->rank.visible[0]=&row;
    n::frame_tail::row_click(context,{0,0},{100,100},10,{10,0},{34.5f,17});
    require(flag->flags==2,"actual row whitelist column");
    n::frame_tail::row_click(context,{0,0},{100,100},10,{10,0},{10.5f,17});
    require(flag->flags==0,"actual row clear column");
    n::frame_tail::row_click(context,{0,0},{100,100},10,{10,0},{22.5f,17});
    require(flag->flags==1,"actual row blacklist column");
    app->session.metrics.line_heights[2]=old_line;business->rank.visible[0]=old_row;
    // Explicit disk/registry failure boundary; production callback restored
    // immediately. Failed persistence must not look like a successful edit.
    auto& fault_api=const_cast<n::frame_tail::Api&>(tail);const auto real_save=fault_api.persist_marks;
    fault_api.persist_marks=[](void*)->std::int32_t{return ERROR_ACCESS_DENIED;};
    n::frame_tail::set_local_flag(context,0x10203040,2,0);
    require(flag->flags==1,"failed persistence rolls back user mark");fault_api.persist_marks=real_save;
    n::frame_tail::set_local_flag(context,0x10203040,3,77);
    require(flag->flags==5&&flag->retained==77,"original transient retained flag remains session-only");
    wchar_t executable[32768]{};require(GetModuleFileNameW(nullptr,executable,32768)!=0,"actual probe path");
    const auto child=std::filesystem::path(executable).parent_path()/"local_marks_restart_native_probe.exe";
    std::wstring command=L"\""+child.wstring()+L"\" \""+output.wstring()+L"\" \""+std::wstring(key.begin(),key.end())+L"\"";
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION process{};
    require(CreateProcessW(child.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&process),"fresh process for actual persisted-state consumer");
    const auto waited=WaitForSingleObject(process.hProcess,15000);DWORD child_exit=STILL_ACTIVE;
    GetExitCodeProcess(process.hProcess,&child_exit);
    if(waited!=WAIT_OBJECT_0){TerminateProcess(process.hProcess,2);WaitForSingleObject(process.hProcess,3000);}
    CloseHandle(process.hThread);CloseHandle(process.hProcess);
    require(waited==WAIT_OBJECT_0&&child_exit==0&&std::filesystem::exists(output/"marks-restart.json"),"independent process restored marks through production startup");
    auto* bytes=static_cast<unsigned char*>(bound.tasks.memory.allocate(bound.tasks.memory.user,24));bytes[0]=0x6a;
    bytes=static_cast<unsigned char*>(bound.tasks.memory.reallocate(bound.tasks.memory.user,bytes,64));
    require(bytes[0]==0x6a&&HeapValidate(platform.heap(),0,bytes),"business alloc/realloc on actual native heap");bound.tasks.reset_memory.release(bound.tasks.reset_memory.user,bytes);
    require(!app->initialization.local_ready.load(),"binding never fabricates startup readiness");
    app->vmm=0;app->target={}; // no native device handle was created or used
    n::font::release_groups(app->session.groups,native.memory);n::font::release_raster(app->session.raster,native.memory);
    for(auto& entry:app->notices.entries)if(entry.text)native.notices.release(native.notices.context,entry.text);
    native.memory.release(native.memory.user,business->mode1_names.buckets);business->mode1_names.buckets=nullptr;
    native.memory.release(native.memory.user,catalog_state.pool.directory);native.memory.release(native.memory.user,catalog_state.pool.pages);catalog_state.pool={};
    native.memory.release(native.memory.user,business->actors.buckets);business->actors.buckets=nullptr;
    ports.reset();app.reset();business.reset();require(HeapValidate(platform.heap(),0,nullptr),"native heap consistent after all port consumers");
    const auto deleted=RegDeleteTreeA(HKEY_CURRENT_USER,key.c_str());require(deleted==ERROR_SUCCESS||deleted==ERROR_FILE_NOT_FOUND,"private registry cleanup");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"notifications\":"<<notifications<<",\"actual_file_log\":true,\"local_event_ring\":true,\"real_lock_thread\":true,\"real_font_metrics\":true,\"binding_only_declared_target\":true,\"real_DMA\":false,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
