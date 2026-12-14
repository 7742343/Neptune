// EB2-only SAME production LocalApplication. The external test runner changes
// only original InitializeEx device arguments to the existing npfile backend.
// No target/ready/kernel return is supplied by this observer.
#include "../application_owner/local_application.hpp"
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace n=neptune;
int main(int argc,char** argv){try{
    if(argc!=5)throw std::runtime_error("private-output package original-vmm original-embree");
    char host[256]{};DWORD length=sizeof(host);
    if(!GetComputerNameA(host,&length)||std::strcmp(host,"PC-20260922EB2"))
        throw std::runtime_error("EB2 only");
    const std::filesystem::path output=argv[1];
    if(!std::filesystem::is_directory(output))throw std::runtime_error("Private output must exist");
    n::application::LocalApplicationFiles files;
    if(n::startup_local::query_paths(n::startup_local::windows_path_api(),files.paths)!=n::startup_local::PathStatus::ready)
        throw std::runtime_error("Actual process paths");
    files.paths.runtime_directory=output.string();files.package=argv[2];
    files.vmm_directory=argv[3];files.embree_directory=argv[4];
    const auto key="Software\\NeptuneRecoveryTests\\LocalSnapshot-"+std::to_string(GetCurrentProcessId());
    files.registry={HKEY_CURRENT_USER,key,key+"\\Microsoft"};
    auto* process=new n::application::LocalApplication(std::move(files));
    std::thread observer([=]{
        const auto deadline=GetTickCount64()+90000;bool reached=false;
        std::ofstream phases(output/"phases.jsonl");int previous=-1;
        while(GetTickCount64()<deadline){
            const auto phase=process->phase();
            if(static_cast<int>(phase)!=previous){
                previous=static_cast<int>(phase);
                phases<<"{\"phase\":"<<previous<<",\"tick\":"<<GetTickCount64()<<"}\n";phases.flush();
            }
            if(phase==n::application::LocalPhase::target_search){reached=true;break;}
            if(phase==n::application::LocalPhase::device_wait&&process->retry_prompt_pending())break;
            Sleep(25);
        }
        auto& app=process->owner();
        const auto window=app.session.window.handle;DWORD_PTR reply=0;
        const auto responsive1=window&&SendMessageTimeoutW(window,WM_NULL,0,0,SMTO_ABORTIFHUNG,2000,&reply);
        Sleep(2000);
        const auto responsive2=window&&SendMessageTimeoutW(window,WM_NULL,0,0,SMTO_ABORTIFHUNG,2000,&reply);
        // This retained snapshot has no TslGame.exe. A real waiting phase,
        // not target-ready, is the positive boundary of THIS test.
        const bool passed=reached&&app.vmm&&app.initialization.local_ready.load()
            &&!app.session.pacing.active.load()&&responsive1&&responsive2;
        {std::ofstream report(output/"observer.json");
            report<<"{\"status\":\""<<(passed?"PASS":"INCOMPLETE")<<"\",\"phase\":"
                <<static_cast<unsigned>(process->phase())<<",\"pid\":"<<GetCurrentProcessId()
                <<",\"hwnd\":"<<reinterpret_cast<std::uintptr_t>(window)
                <<",\"vmm\":"<<app.vmm<<",\"active\":"<<unsigned(app.session.pacing.active.load())
                <<",\"local_ready\":"<<unsigned(app.initialization.local_ready.load())
                <<",\"peripheral_pid\":"<<app.peripheral_pid
                <<",\"responsive_checks\":"<<(unsigned(bool(responsive1))+unsigned(bool(responsive2)))
                <<",\"target_found\":false,\"static_snapshot\":true,\"whole_application\":false}\n";
        }
        phases.close();
        if(window)PostMessageW(window,WM_CLOSE,0,0);else ExitProcess(2);
    });
    observer.detach();process->run();
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
