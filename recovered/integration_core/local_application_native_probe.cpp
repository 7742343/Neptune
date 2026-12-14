// EB2-only consumer: SAME startup and original DLLs, isolated files/registry.
// It does not replace a business/API function or turn missing DMA into success.
#include "../application_owner/local_application.hpp"
#include <cstring>
#include <fstream>
#include <iostream>
#include <thread>
#include <stdexcept>

namespace n=neptune;
int main(int argc,char** argv){try{
    if(argc!=5)throw std::runtime_error("private-output package original-vmm original-embree");
    char host[256]{};DWORD length=sizeof(host);
    if(!GetComputerNameA(host,&length)||std::strcmp(host,"PC-20260922EB2"))throw std::runtime_error("EB2 only");
    const std::filesystem::path output=argv[1];
    if(!std::filesystem::is_directory(output))throw std::runtime_error("Private output must exist");
    n::application::LocalApplicationFiles files;
    if(n::startup_local::query_paths(n::startup_local::windows_path_api(),files.paths)!=n::startup_local::PathStatus::ready)
        throw std::runtime_error("Actual process paths");
    files.paths.runtime_directory=output.string();files.package=argv[2];files.vmm_directory=argv[3];files.embree_directory=argv[4];
    const auto key="Software\\NeptuneRecoveryTests\\LocalApplication-"+std::to_string(GetCurrentProcessId());
    files.registry={HKEY_CURRENT_USER,key,key+"\\Microsoft"};
    auto* process=new n::application::LocalApplication(std::move(files));
    std::thread observer([=]{
        const auto deadline=GetTickCount64()+45000;bool passed=false;std::string reason="deadline before original device-failure prompt";
        while(GetTickCount64()<deadline){
            auto& app=process->owner();
            if(process->phase()==n::application::LocalPhase::device_wait){
                const auto window=app.session.window.handle;
                if(window&&app.initialization.status==1&&process->retry_prompt_pending()){
                    passed=!app.vmm&&!app.session.pacing.active.load()&&!app.initialization.local_ready.load()
                        &&app.settings.popup_notifications&&app.frames.sequence==0
                        &&GetClassLongPtrW(window,GCLP_HICON)!=0;
                    // Any failed InitializeEx can produce this prompt. Its
                    // actual cause must come from the unmodified DLL result,
                    // not be inferred from the phase/confirmation controls.
                    reason=passed?"original device-initialization failure prompt; cause recorded separately; no readiness fabricated":"unexpected startup state";
                    break;
                }
            }
            Sleep(25);
        }
        auto& app=process->owner();
        {std::ofstream report(output/"observer.json");report<<"{\"status\":\""<<(passed?"PASS":"FAIL")
            <<"\",\"phase\":"<<static_cast<unsigned>(process->phase())<<",\"pid\":"<<GetCurrentProcessId()
            <<",\"hwnd\":"<<reinterpret_cast<std::uintptr_t>(app.session.window.handle)
            <<",\"vmm\":"<<app.vmm<<",\"active\":"<<unsigned(app.session.pacing.active.load())
            <<",\"local_ready\":"<<unsigned(app.initialization.local_ready.load())
            <<",\"window_class_icon\":"<<(GetClassLongPtrW(app.session.window.handle,GCLP_HICON)?"true":"false")
            <<",\"whole_application\":false,\"reason\":\""<<reason<<"\"}\n";}
        // Leave a short evidence window, then close only this test's window.
        // Actual shutdown remains render-thread CAA4/CB08, not TerminateProcess.
        Sleep(1500);
        if(app.session.window.handle)PostMessageW(app.session.window.handle,WM_CLOSE,0,0);
        else ExitProcess(2);
    });
    observer.detach();process->run();
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
