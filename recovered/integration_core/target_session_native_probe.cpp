// EB2-only binding/negative-path test. Selected-instance tokens are inspected,
// never passed to VMM. No positive target, DMA or geometry start is simulated.
#include "../business_owner/target_session.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include "../startup_local/build_identity.hpp"
#include "../startup_local/target_activation.hpp"
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace n=neptune;
namespace {
unsigned checks=0;
void require(bool ok,const char* message){++checks;if(!ok)throw std::runtime_error(message);}
void* forbidden_menu(void*,std::uint32_t,std::size_t){throw std::runtime_error("menu dispatch is not exercised");}
void forbidden_toggle(void*){throw std::runtime_error("sharing dispatch is not exercised");}
struct ActivationObservation {
    n::startup_local::TargetActivation state;
    std::int32_t result;
    unsigned calls=0;
};
std::int32_t activation_write(void* user,n::recovered::RegistryArea area,const char* key,const void* data,std::uint32_t size){
    auto& o=*static_cast<ActivationObservation*>(user);++o.calls;
    require(area==n::recovered::RegistryArea::neptune&&std::strcmp(key,"last_gamename")==0&&size==1,"original last_gamename registry ABI");
    require(data==&o.state.mode&&o.state.mode==1&&o.state.native_window==7&&o.state.active.load()==0,"mode before persist, window/active after persist");
    return o.result;
}
}
int main(int argc,char** argv){try{
    require(argc==4,"private-output original-vmm-directory original-embree-directory");
    char host[256]{};DWORD size=sizeof(host);
    require(GetComputerNameA(host,&size)&&std::strcmp(host,"PC-20260922EB2")==0,"verified EB2 only");
    const std::filesystem::path output=argv[1];require(std::filesystem::is_directory(output),"existing private output");
    require(n::vmm_runtime::load_checked(std::filesystem::path(argv[2]).c_str()).ready,"designated original LeechCore/VMM");
    require(n::embree_runtime::load_checked(argv[3]).ready,"original Embree");
    const auto key="Software\\NeptuneRecoveryTests\\TargetSession-"+std::to_string(GetCurrentProcessId());
    const std::array<std::uint8_t,16> unused_iv{};
    n::startup_local::Paths paths;
    require(n::startup_local::query_paths(n::startup_local::windows_path_api(),paths)==n::startup_local::PathStatus::ready,"actual startup paths");
    n::application::NativeServices platform(output.string(),paths.executable_basename(),unused_iv,{HKEY_CURRENT_USER,key,key+"\\Microsoft"});
    auto native=platform.services();
    std::uint8_t mode=0,draw=0,timing=0,escape=0,rank=0;
    std::uint32_t blocker=0;float x=0,y=0;std::uint16_t previous=0;
    n::business_owner::Globals globals{mode,draw,blocker,x,y,timing,escape,previous,rank};
    auto business=std::make_unique<n::business_owner::Owner>();
    auto app=std::make_unique<n::application::Owner>(native,business->application_bindings(globals),output.string());
    platform.bind(*app);
    bool rejected=false;
    try{n::business_owner::TargetSession early(platform,*app,*business,globals,paths);}catch(const std::logic_error&){rejected=true;}
    require(rejected,"local identity storage is a real constructor precondition");
    business->local.initialize({native.memory.user,native.memory.allocate,native.memory.release});
    rejected=false;try{n::business_owner::TargetSession missing(platform,*app,*business,globals,paths);}catch(const std::logic_error&){rejected=true;}
    require(rejected,"missing selected process is not a usable session");
    app->vmm=0x13570000;app->target.pid=404;app->target.eprocess=0xffff800000004000ull;
    app->target.creation_time=123;app->target.image_base=0x7ff600000000ull;
    {
        n::render_options::set_optimization(app->options,1);
        n::business_owner::TargetSession session(platform,*app,*business,globals,paths);
        const auto& catalog=session.catalog();const auto ports=session.ports().services();
        require(&catalog.state.cache==&business->mode1_names,"no duplicate mode1 cache");
        require(&catalog.state.pool==&session.assembly().catalog().state.pool,"single name-root pool across actual consumers");
        require(catalog.state.options==app->configuration.storage.at(0x2a6200),"actual configuration option block");
        require(*catalog.state.default_option==1,"decrypted fallback byte, not packed file22");
        app->settings.language_id=6;require(catalog.state.language==6,"live canonical language");
        app->settings.language_id=1;require(catalog.state.language==1,"no cached language copy");
        require(catalog.remote.live_pid==&app->target.pid&&catalog.remote.live_vmm==&app->vmm,"canonical target readers");
        require(&ports.decoder==&session.decoder().program()&&ports.live_decoder==&session.decoder(),"one live decoder owner");
        require(ports.memory.optimization==1&&ports.memory.operations[0].initialize,"real standard scatter binding");
        require(ports.memory.optimization_user==&app->options,"target cannot bind a separate optimization word");
        n::render_options::set_optimization(app->options,0);
        require(ports.memory.current_optimization()==0,"target sees live option changes");
        require(!session.decoder().available()&&!catalog.state.pool.root,"binding does not invent decoder or names");
        require(!business->actors.buckets&&!business->mode1_names.buckets&&!business->batch.scatter.handle&&!session.assembly().geometry_runtime(),"construction does not initialize caches or start workers");
        require(business->primary_advance.runtime_directory==paths.runtime_directory.c_str()&&business->primary_advance.executable_basename==paths.executable_basename(),"actual startup paths reach task0");
        require(business->primary_advance.build_timestamp==n::startup_local::original_build::timestamp&&std::strcmp(business->primary_advance.reference_name,n::startup_local::original_build::reference_name)==0,"local version metadata supplied without a server");
        n::render_runtime::Boundaries boundaries{nullptr,nullptr,{&checks,forbidden_menu},forbidden_toggle};
        session.producer().bind(boundaries);
        require(boundaries.user==&session.producer()&&boundaries.produce54a28==n::business_owner::FrameProducer::produce,"real frame producer bound, not a no-op");
        require(boundaries.additional_fields.user==&checks&&boundaries.additional_fields.resolve==forbidden_menu&&boundaries.sharing_toggle==forbidden_toggle,"frame binding preserves independent menu responsibilities");
        auto* allocation=static_cast<unsigned char*>(catalog.memory.allocate(catalog.memory.user,64));allocation[0]=0x6b;
        allocation=static_cast<unsigned char*>(catalog.memory.reallocate(catalog.memory.user,allocation,96));
        require(allocation[0]==0x6b&&HeapValidate(platform.heap(),0,allocation),"catalog uses real private allocator/reallocator");
        native.memory.release(native.memory.user,allocation);
        // The invalid live handle is removed BEFORE prepare can reach any VMM
        // callback. The actual TargetReader validation must reject it.
        app->vmm=0;const auto result=session.prepare();
        require(!result&&result.stage==n::business_owner::TargetStage::name_pool_failed&&!result.names,"failed live input stops preparation at the real decoder boundary");
        require(session.decoder().status().error==n::pointer_transform::Error::binding
            &&!session.decoder().has_image_identity()&&!session.decoder().observation().api,
            "diagnostic keeps pre-read binding rejection separate from image or VMM failures");
        require(!business->batch.scatter.handle&&!business->actors.buckets&&!business->mode1_names.buckets&&!session.assembly().geometry_runtime(),"failed name root cannot continue into scatter or geometry");
        require(!app->initialization.local_ready.load()&&!app->session.pacing.active.load(),"no readiness or running flag fabricated");
        require(!catalog.state.pool.root&&!catalog.state.pool.directory&&!catalog.state.pool.pages,"failure publishes no partial name pool");
        app->settings.mode=2;app->interaction.native_window=7;
        const auto started=session.start();
        require(!started&&started.stage==n::business_owner::TargetStage::name_pool_failed&&app->settings.mode==2
            &&app->interaction.native_window==7&&!app->session.pacing.active.load(),"failed target startup cannot reach activation");
    }
    // Independent activation-tail component checks, not positive prepare or
    // target startup acceptance. Original registry statuses0/5 were observed.
    for(const auto result:{0,5}){
        std::uint8_t mode_value=2,native_window=7;std::atomic<std::uint8_t> active_value{0};
        ActivationObservation observed{{mode_value,native_window,active_value},result};
        n::recovered::StartupEnvironment registry{};registry.context=&observed;registry.set_binary=activation_write;
        n::startup_local::activate_mode1(observed.state,registry);
        require(observed.calls==1&&mode_value==1&&!native_window&&active_value.load()==1,"original activation ignores registry success/failure");
    }
    n::startup_local::activate_mode1({app->settings.mode,app->interaction.native_window,app->session.pacing.active},native.registry);
    std::uint8_t saved_mode=0;DWORD saved_size=1,type=0;
    require(RegGetValueA(HKEY_CURRENT_USER,key.c_str(),"last_gamename",RRF_RT_REG_BINARY,&type,&saved_mode,&saved_size)==ERROR_SUCCESS
        &&saved_mode==1&&saved_size==1,"activation uses actual isolated registry");
    require(app->radar_owner_shared()&&app->peripheral.canonical_mode==&app->session.pacing.active,"render,radar and peripheral share original2E8203");
    require(!app->initialization.local_ready.load(),"activation does not rewrite independent local initialization flag");
    app->session.pacing.active.store(0);
    app->vmm=0;app->target={};app.reset();business.reset();
    require(HeapValidate(platform.heap(),0,nullptr),"private heap after session teardown");
    const auto deleted=RegDeleteTreeA(HKEY_CURRENT_USER,key.c_str());require(deleted==ERROR_SUCCESS||deleted==ERROR_FILE_NOT_FOUND,"private registry cleanup");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"production_target_composition\":true,\"positive_prepare_tested\":false,\"target_memory_read\":false,\"real_DMA\":false,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
