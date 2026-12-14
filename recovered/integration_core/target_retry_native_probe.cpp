// EB2-only actual status owner; original retained caller inputs, not DMA/game.
#include "../application_owner/startup_services.hpp"
#include "../business_owner/business_owner.hpp"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace n=neptune;
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("output-directory original-status-buffer");
    char host[256]{};DWORD length=sizeof(host);
    if(!GetComputerNameA(host,&length)||std::strcmp(host,"PC-20260922EB2"))throw std::runtime_error("EB2 only");
    const std::filesystem::path output=argv[1];
    if(!std::filesystem::is_directory(output))throw std::runtime_error("private existing output required");
    const std::array<std::uint8_t,16> unused_iv{};
    const auto key="Software\\NeptuneRecoveryTests\\TargetRetry-"+std::to_string(GetCurrentProcessId());
    n::application::NativeServices platform(output.string(),"target_retry_native_probe.exe",unused_iv,
        {HKEY_CURRENT_USER,key,key+"\\Microsoft"});
    std::uint8_t mode=0,draw=0,timing=0,escape=0,rank=0;std::uint16_t previous=0;
    std::uint32_t blocker=0;float x=0,y=0;
    n::business_owner::Globals globals{mode,draw,blocker,x,y,timing,escape,previous,rank};
    auto business=std::make_unique<n::business_owner::Owner>();
    auto app=std::make_unique<n::application::Owner>(platform.services(),business->application_bindings(globals),output.string());
    platform.bind(*app);n::application::StartupServices startup(platform,*app);
    // The old retained helper-entry fixture has creation_time0. Preserve this
    // explicit status input only; production selection rejects that identity.
    app->target.working_set=0x12345000;app->target.creation_time=0;
    std::array<std::array<char16_t,256>,13> original{};
    std::ifstream in(argv[2],std::ios::binary);in.read(reinterpret_cast<char*>(original.data()),sizeof(original));
    if(!in||in.peek()!=EOF)throw std::runtime_error("exact original13 status buffers required");
    unsigned checks=0;
    for(unsigned language=0;language<13;++language){
        app->settings.language_id=language;app->status.current_generation=100+language;
        startup.target_image_wait(-1,UINT64_C(134384172615607368));
        for(unsigned i=0;i<13;++i){
            if(std::char_traits<char16_t>::compare(app->status.translations[i],original[i].data(),
                std::char_traits<char16_t>::length(original[i].data())+1))throw std::runtime_error("original status translation mismatch");
            ++checks;
        }
        const auto units=std::char_traits<char16_t>::length(original[language].data());
        if(std::char_traits<char16_t>::compare(app->status.primary,original[language].data(),units+1)
            ||app->status.primary_bytes!=units*2+2||!app->status.primary_enabled
            ||app->status.displayed_generation!=app->status.current_generation)
            throw std::runtime_error("same renderer status owner mismatch");
        ++checks;
        if(app->session.pacing.active.load()||business->local.initialized()||business->batch.scatter.handle)
            throw std::runtime_error("status cannot fabricate initialization");
        ++checks;
    }
    startup.target_search();
    if(!app->status.primary_enabled)throw std::runtime_error("search notice required");
    ++checks;
    std::ofstream(output/"status.json")<<"{\"status\":\"PASS\",\"checks\":"<<checks
        <<",\"original_languages\":13,\"same_renderer_owner\":true,\"whole_application\":false}\n";
    std::cout<<"PASS checks="<<checks<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
