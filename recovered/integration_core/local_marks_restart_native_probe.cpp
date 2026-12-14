// Fresh EB2 process: restore actual persisted marks through production startup.
// The event is explicitly signalled for this component test; no renderer/DMA.
#include "../application_owner/native_services.hpp"
#include "../business_owner/business_owner.hpp"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace n=neptune;
namespace {
unsigned checks=0;
void require(bool ok,const char* text){++checks;if(!ok)throw std::runtime_error(text);}
}
int main(int argc,char** argv){try{
    require(argc==3,"private-output private-registry-key");
    char host[256]{};DWORD length=sizeof(host);
    require(GetComputerNameA(host,&length)&&!std::strcmp(host,"PC-20260922EB2"),"EB2 only");
    const std::filesystem::path output=argv[1];const std::string key=argv[2];
    require(std::filesystem::is_directory(output)&&key.starts_with("Software\\NeptuneRecoveryTests\\NativePorts-"),"isolated existing test store");
    const std::array<std::uint8_t,16> unused_iv{};
    n::application::NativeServices platform(output.string(),"local_marks_restart_native_probe.exe",unused_iv,
        {HKEY_CURRENT_USER,key,key+"\\Microsoft"});
    std::uint8_t mode=0,draw=0,timing=0,escape=0,rank=0;std::uint16_t previous=0;
    std::uint32_t blocker=0;float x=0,y=0;
    n::business_owner::Globals globals{mode,draw,blocker,x,y,timing,escape,previous,rank};
    auto business=std::make_unique<n::business_owner::Owner>();
    auto app=std::make_unique<n::application::Owner>(platform.services(),business->application_bindings(globals),output.string());
    platform.bind(*app);app->create_startup_event();
    require(!business->identity_advance.account_flags&&!app->initialization.local_ready.load(),"fresh process has no inherited table or readiness");
    require(SetEvent(app->initialization.event)!=0,"explicit component-test startup event input");
    require(app->initialize_business_and_wait()==WAIT_OBJECT_0,"production restore before local readiness publication");
    const auto* black=n::identity_task_advance::lookup_flags(business->identity_advance,0x10203040);
    const auto* white=n::identity_task_advance::lookup_flags(business->identity_advance,0x20203040);
    const auto* removed=n::identity_task_advance::lookup_flags(business->identity_advance,0x77770000);
    require(black&&black->flags==1&&!black->retained&&!black->generation,"black mark restored without transient account state");
    require(white&&white->flags==2&&white!=black,"colliding table bucket restored as distinct identity");
    require(!removed,"cleared mark is not persisted");
    require(app->initialization.local_ready.load()&&business->local.initialized()&&
        !business->local.requests.head&&!business->local.requests.tail,"actual table initialized without server queue");
    // Reject a malformed local value before applying a partial table. Keep the
    // original registry bytes intact: fault input is a separate API test port.
    const std::uint32_t invalid[]{0x314d504e,2,0x99990000,1,0xaaaa0000,3};
    auto registry=platform.services().registry;
    registry.context=const_cast<std::uint32_t*>(invalid);
    registry.get_binary=[](void* p,n::recovered::RegistryArea,const char*,void* out,std::uint32_t* size)->std::int32_t{
        if(out){if(*size<24)return ERROR_MORE_DATA;std::memcpy(out,p,24);}*size=24;return ERROR_SUCCESS;
    };
    require(business->local.load_marks(registry)==ERROR_INVALID_DATA&&
        !n::identity_task_advance::lookup_flags(business->identity_advance,0x99990000),"malformed input never partially changes live marks");
    std::ofstream report(output/"marks-restart.json");
    report<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"pid\":"<<GetCurrentProcessId()
        <<",\"fresh_process\":true,\"actual_registry_restore\":true,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
