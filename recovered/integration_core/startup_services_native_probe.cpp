#include "../application_owner/startup_services.hpp"
#include "../business_owner/business_owner.hpp"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace n=neptune;
namespace {unsigned checks=0;void require(bool value,const char* reason){++checks;if(!value)throw std::runtime_error(reason);}}
int main(int argc,char** argv){try{
    require(argc==3,"private-output original-vmm-directory");
    char hostname[256]{};DWORD length=sizeof(hostname);
    require(GetComputerNameA(hostname,&length)&&std::strcmp(hostname,"PC-20260922EB2")==0,"verified EB2 only");
    const std::filesystem::path directory=argv[1];require(std::filesystem::is_directory(directory),"existing test directory");
    require(n::vmm_runtime::load_checked(std::filesystem::path(argv[2]).c_str()).ready,"designated original VMM/LeechCore exports");
    const auto key="Software\\NeptuneRecoveryTests\\StartupServices-"+std::to_string(GetCurrentProcessId());
    const std::array<std::uint8_t,16> unused_iv{}; // no saved network device in this isolated key
    n::application::NativeServices platform(directory.string(),"startup_services_native_probe.exe",unused_iv,
        {HKEY_CURRENT_USER,key,key+"\\Microsoft"});
    const auto native=platform.services();
    std::uint8_t mode=0,draw=0,timing=0,escape=0,rank=0;
    std::uint32_t blocker=0;float x=0,y=0;std::uint16_t previous=0;
    n::business_owner::Globals globals{mode,draw,blocker,x,y,timing,escape,previous,rank};
    auto business=std::make_unique<n::business_owner::Owner>();
    auto app=std::make_unique<n::application::Owner>(native,business->application_bindings(globals),directory.string());
    platform.bind(*app);n::application::StartupServices ports(platform,*app);
    auto env=ports.discovery_environment();auto* buffer=env.discovery.allocate(env.discovery.context,8192);
    require(HeapValidate(platform.heap(),0,buffer),"discovery allocation uses actual private heap");env.discovery.release(env.discovery.context,buffer);
    require(env.discovery.context==&ports&&env.refresh.user==&ports&&env.refresh.failed_notice,
        "discovery/refresh share actual startup services");
    require(n::vmm_discovery::bind_original_runtime(env,0)&&env.discovery.memory.read
        &&env.information&&env.scatter.operations[0].initialize&&env.current_pid==&GetCurrentProcessId,
        "real original exports bind without creating target handles");
    require(env.discovery.context==&ports&&env.log_cursor&&env.log_display&&env.discovery.log_preset,
        "original export binding preserves allocator and diagnostic consumers");
    bool rejected=false;try{ports.optimize();}catch(const std::logic_error&){rejected=true;}
    require(rejected&&!app->vmm,"optimization cannot fabricate a device handle");
    using S=n::vmm_sampling::Notice;using O=n::vmm_optimization::Notice;
    ports.sampling_notice(&ports,S::vmm_truncated,600,512);
    ports.sampling_notice(&ports,S::vmm_map,17,1);
    ports.sampling_notice(&ports,S::leech_map,8,0);
    ports.sampling_notice(&ports,S::leech_truncated,700,256);
    ports.sampling_notice(&ports,S::unavailable,0,0);
    ports.optimization_notice(&ports,O::sample_short,12,29);
    ports.optimization_notice(&ports,O::entire_speed,123.25,0);
    ports.optimization_notice(&ports,O::segment_speed,90.5,0);
    ports.optimization_notice(&ports,O::relative_scale,95.75,0);
    env.discovery.log_preset(&ports,"win32kbase.sys",0x12345678,0x1100,true,22631);
    env.log_cursor(&ports,"win32kfull.sys",0x23456789,0x2200,false,true,22631);
    env.log_display(&ports,"win32kbase.sys",0x3456789a,0x3300,true,false,22631);
    platform.diagnostics().finish();std::ifstream file(platform.diagnostics().path(),std::ios::binary);
    const std::string log((std::istreambuf_iterator<char>(file)),{});
    require(log.find("vmm map: 17 ranges (via refresh retry)")!=std::string::npos,"sampling callback uses string argument not Boolean-as-pointer");
    require(log.find("sampled only 12/29")!=std::string::npos&&log.find("123.25 MB/s")!=std::string::npos
        &&log.find("90.50 MB/s")!=std::string::npos&&log.find("95.75 %")!=std::string::npos,"original integer/double formatting ABI");
    require(log.find("keyboard module=win32kbase.sys timestamp=12345678 offset=00001100 relative=1 build=22631")!=std::string::npos
        &&log.find("cursor module=win32kfull.sys timestamp=23456789")!=std::string::npos
        &&log.find("display module=win32kbase.sys timestamp=3456789A")!=std::string::npos,"real local file receives all discovery fields");
    std::uint8_t game_type=0xee;rejected=false;
    try{app->initialize_auxiliaries(game_type);}catch(const std::logic_error&){rejected=true;}
    require(rejected&&game_type==0xee&&!app->radar.event,"auxiliary stage rejects premature execution");
    HKEY created=nullptr;require(RegCreateKeyExA(HKEY_CURRENT_USER,key.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&created,nullptr)==ERROR_SUCCESS,"isolated registry root");RegCloseKey(created);
    const std::uint8_t stored_game=2;
    require(n::recovered::write_binary_setting_inferred(native.registry,n::recovered::RegistryArea::neptune,"game_type",&stored_game,1),"store original game_type");
    require(app->initialize_local()==n::startup_local::FontStatus::ready,"real language/font/options setup");
    app->initialize_auxiliaries(game_type);
    const auto deadline=GetTickCount64()+15000;
    while(app->devices().state().testing_lock.load()||InterlockedCompareExchange64(&app->radar.operation,0,0)){
        require(GetTickCount64()<deadline,"actual automatic workers must settle");Sleep(25);
    }
    require(game_type==stored_game&&mode==0,"previous game_type distinct from current target_mode");
    unsigned registered=0;
    for(const auto* table:{&app->configuration.tables.esp,&app->configuration.tables.ar[0],
        &app->configuration.tables.items[0],&app->configuration.tables.advanced})
        for(const auto& slot:table->slots)registered+=slot.occupied!=0;
    require(registered==480&&app->configuration.ar.capacity==3&&app->configuration.items.capacity==4,"original descriptor and preset initialization");
    require(!app->radar.connected&&app->radar.status==1&&app->radar.event,"actual disabled saved-radar worker");
    n::web_radar::Saved radar{};
    require(n::recovered::read_binary_setting_inferred(native.registry,n::recovered::RegistryArea::neptune,
        "radar_data_v2",&radar,sizeof(radar),true)&&!radar.enabled&&std::strcmp(radar.address.data(),"127.0.0.1")==0,"automatic worker persists default settings");
    require(!app->devices().settings().first_load&&!app->devices().state().status.connected,"real device enumeration does not become hardware success");
    require(!app->initialization.local_ready.load()&&!app->session.pacing.active.load()&&!app->vmm,"auxiliary startup leaves actual readiness to later stages");
    CloseHandle(reinterpret_cast<HANDLE>(app->radar.event));app->radar.event=0;
    require(RegDeleteTreeA(HKEY_CURRENT_USER,key.c_str())==ERROR_SUCCESS,"isolated registry cleanup");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"registered_fields\":"<<registered
        <<",\"actual_automatic_device_radar_workers\":true,\"original_exports_bound\":true,\"whole_application\":false,\"real_DMA\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
