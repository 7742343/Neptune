// EB2 only: all actual menu bind sites + native menu radar callback/registry.
// Resolving fields does not establish full-window, game, or DMA acceptance.
#include "../application_owner/menu_binding.hpp"
#include "../application_owner/native_services.hpp"
#include "../business_owner/business_owner.hpp"
#include "../web_radar/original_data.hpp"
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace n=neptune;
namespace {
unsigned checks=0;
void require(bool value,const char* reason){++checks;if(!value)throw std::runtime_error(reason);}
void forbidden_producer(void*){throw std::runtime_error("field/action checks must not run business frames");}
void wait_radar(n::web_radar::State& radar){
    const auto deadline=GetTickCount64()+10000;
    while(InterlockedCompareExchange64(&radar.operation,0,0)){
        require(GetTickCount64()<deadline,"bounded radar operation");Sleep(2);
    }
}
}
int main(int argc,char** argv){try{
    require(argc==4,"output-directory loopback-port expected-ack");
    char host[256]{};DWORD length=sizeof(host);
    require(GetComputerNameA(host,&length)&&std::strcmp(host,"PC-20260922EB2")==0,"verified EB2 only");
    const auto directory=std::filesystem::path(argv[1]);require(std::filesystem::is_directory(directory),"existing test directory");
    const auto key="Software\\NeptuneRecoveryTests\\MenuBinding-"+std::to_string(GetCurrentProcessId());
    const std::array<std::uint8_t,16> unused_iv{};
    n::application::NativeServices platform(directory.string(),"menu_binding_native_probe.exe",unused_iv,
        {HKEY_CURRENT_USER,key,key+"\\Microsoft"});
    const auto services=platform.services();
    std::uint8_t mode=0,draw=0,timing=0,escape=0,rank=0;
    std::uint32_t blocker=0;float x=0,y=0;std::uint16_t previous=0;
    n::business_owner::Globals globals{mode,draw,blocker,x,y,timing,escape,previous,rank};
    auto business=std::make_unique<n::business_owner::Owner>();
    auto app=std::make_unique<n::application::Owner>(services,business->application_bindings(globals),directory.string());
    platform.bind(*app);
    n::application::MenuBinding menu(*app,business->sharing.ui_source);
    n::render_runtime::Environment environment{};platform.bind_render_environment(environment);
    environment.business.user=&checks;environment.business.produce54a28=forbidden_producer;
    menu.bind(environment.business);
    require(environment.business.user==&checks&&environment.business.produce54a28==forbidden_producer,"menu binding preserves producer owner");
    require(environment.business.additional_fields.user==&menu,"separate menu callback context");
    n::render_runtime::Runtime runtime(app->render_owners(),business->render_shared(globals),environment);
    const struct Field {std::uint32_t rva;std::size_t size;} fields[]={
#include "menu_required_fields.inc"
    };
    unsigned resolved=0;
    for(const auto& f:fields){
        auto* value=runtime.menu_field(f.rva,f.size);
        if(!value)std::cerr<<"unresolved menu field 0x"<<std::hex<<f.rva<<" width "<<f.size<<'\n';
        require(value!=nullptr,"all recovered menu fields have real owners");++resolved;
    }
    require(!menu.field(0xdeadbeef,1)&&!menu.field(0x28f153,2)&&!menu.field(0x2a7410,63),"unknown/oversized field rejection");
    require(runtime.menu_field(0x29f860,1)==&business->sharing.config.share_enabled,"sharing config remains the canonical business owner");
    require(runtime.menu_field(0x2a7410,62)==app->radar.address.data()&&runtime.menu_field(0x2a744e,12)==app->radar.port.data(),"live radar editable buffers");
    require(runtime.menu_field(0x2a7460,104)==app->radar.status_labels.data()&&runtime.menu_field(0x2a74d0,104)==app->radar.button_labels.data(),"all13 live radar labels");
    require(runtime.menu_field(0x28f153,1)==&menu.sharing_ui().connected&&!menu.sharing_ui().connected,"actual disconnected sharing publication");
    require(runtime.menu_field(0x29f990,104)==menu.sharing_ui().text.status.data(),"canonical sharing status table");
    for(unsigned i=0;i<13;++i)require(menu.sharing_ui().text.status[i]&&menu.sharing_ui().text.traffic[i]
        &&menu.sharing_ui().text.speed[i],"all13 status/counter labels initialized by original publisher");
    require(!business->sharing.thread_handle&&!business->sharing.connection_state&&!app->session.pacing.active.load()
        &&!app->initialization.local_ready.load(),"binding never fabricates a server connection or startup completion");
    HKEY created=nullptr;
    require(RegCreateKeyExA(HKEY_CURRENT_USER,key.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&created,nullptr)==ERROR_SUCCESS,"private registry key");
    RegCloseKey(created);
    const auto digits=std::to_string(std::stoul(argv[2]));require(digits.size()<=5,"loopback port");
    auto* port=static_cast<char16_t*>(runtime.menu_field(0x2a744e,12));
    for(std::size_t i=0;i<6;++i)port[i]=i<digits.size()?static_cast<char16_t>(digits[i]):0;
    app->web_radar_runtime().initialize();
    auto action=[&]{environment.business.sharing_toggle(environment.business.additional_fields.user);wait_radar(app->radar);};
    action();
    const bool expected=std::strcmp(argv[3],"1")==0;
    require(bool(app->radar.connected)==expected&&app->radar.status==(expected?4:5),"real menu callback requires original protocol ACK");
    n::web_radar::Saved saved{};
    require(n::recovered::read_binary_setting_inferred(services.registry,n::recovered::RegistryArea::neptune,
        "radar_data_v2",&saved,sizeof(saved),true)&&bool(saved.enabled)==expected,"real menu callback persists original radar_data_v2");
    require(std::strcmp(saved.address.data(),"127.0.0.1")==0&&std::strcmp(saved.port.data(),digits.c_str())==0,"exact persisted menu endpoint");
    for(unsigned i=0;i<13;++i)require(app->radar.status_labels[i]==(expected?n::web_radar::original::connected[i]:n::web_radar::original::failed[i]),"same label owner observes worker status");
    if(expected){action();require(!app->radar.connected&&app->radar.status==1,"real menu disconnect");}
    require(!business->sharing.thread_handle&&!business->sharing.connection_state,"radar action never launches removed original-server worker");
    CloseHandle(reinterpret_cast<HANDLE>(app->radar.event));app->radar.event=0;
    require(RegDeleteTreeA(HKEY_CURRENT_USER,key.c_str())==ERROR_SUCCESS,"private registry cleanup");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"typed_fields\":"<<resolved
        <<",\"actual_winhttp_and_registry\":true,\"expected_ack\":"<<expected<<",\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
