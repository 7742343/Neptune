// EB2 component: real message owner, native thread exit and selection mutex.
// Caller stage is an explicit failure input, not real geometry/application.
#include "../application_owner/native_services.hpp"
#include "../application_owner/local_startup.hpp"
#include "../application_owner/target_failure_text.hpp"
#include "../business_owner/frame_producer_binding.hpp"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace n=neptune;
namespace {
unsigned checks=0;
void require(bool ok,const char* text){++checks;if(!ok)throw std::runtime_error(text);}
struct Failure {
    std::atomic<std::uint8_t> active{0};n::business_owner::FrameDispatch dispatch{active};
    n::messages::State state{};n::messages::Api api{};const char16_t* text=nullptr;
    std::atomic<bool> entered{false},reacquired{false};
    const char16_t* leave_selection(){auto selection=dispatch.quiesce();selection.select(nullptr);entered=true;return text;}
    static DWORD WINAPI entry(void* user){auto& self=*static_cast<Failure*>(user);
        const auto* message=self.leave_selection();
        n::application::fail_startup_message(n::messages::view(self.state),self.api,message);
    }
    static DWORD WINAPI reenter(void* user){auto& self=*static_cast<Failure*>(user);
        auto selection=self.dispatch.quiesce();selection.select(nullptr);self.reacquired=true;return 0;
    }
};
}
int main(int argc,char** argv){try{
    require(argc==2,"private-output directory");char host[256]{};DWORD count=sizeof(host);
    require(GetComputerNameA(host,&count)&&!std::strcmp(host,"PC-20260922EB2"),"EB2 only");
    const std::filesystem::path output=argv[1];require(std::filesystem::is_directory(output),"existing private output");
    const std::array<std::uint8_t,16> unused_iv{};
    const auto key="Software\\NeptuneRecoveryTests\\TargetFailure-"+std::to_string(GetCurrentProcessId());
    n::application::NativeServices platform(output.string(),"target_failure_exit_native_probe.exe",unused_iv,
        {HKEY_CURRENT_USER,key,key+"\\Microsoft"});
    std::ofstream text_out(output/"messages.utf16.bin",std::ios::binary);
    for(unsigned language=0;language<13;++language){
        Failure self;self.api=platform.services().messages;self.text=n::application::target_text::geometry_failed[language];
        const auto thread=CreateThread(nullptr,0,Failure::entry,&self,0,nullptr);
        require(thread&&WaitForSingleObject(thread,5000)==WAIT_OBJECT_0,"real startup thread terminates");
        DWORD code=STILL_ACTIVE;require(GetExitCodeThread(thread,&code)&&code==0,"original exit0");CloseHandle(thread);
        const auto* node=self.state.head;const auto units=std::char_traits<char16_t>::length(self.text)+1;
        require(self.entered&&!self.active&&node&&node->kind==1&&node->text_bytes==units*2&&
            !std::memcmp(node->text,self.text,units*2),"original complete text, no ready publication");
        require(self.state.active&&!self.state.exit_requested&&!node->accept&&!node->cancel,"persistent error; renderer can close process");
        const auto reader=CreateThread(nullptr,0,Failure::reenter,&self,0,nullptr);
        require(reader&&WaitForSingleObject(reader,5000)==WAIT_OBJECT_0&&self.reacquired,"selection lock not abandoned by native thread exit");
        CloseHandle(reader);text_out.write(reinterpret_cast<const char*>(node->text),units*2);
        self.api.release(self.api.user,node->text);self.api.release(self.api.user,self.state.head);
    }
    std::ofstream(output/"exit.json")<<"{\"status\":\"PASS\",\"checks\":"<<checks
        <<",\"actual_thread_exits\":13,\"selection_reacquired\":13,\"whole_application\":false}\n";
    std::cout<<"PASS checks="<<checks<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
