// Isolated EB2 component consumer: actual native services/thread exits and
// system RNG. Datagram boundary captures bytes, not firmware/DMA acceptance.
#include "../application_owner/native_services.hpp"
#include "../application_owner/local_startup.hpp"
#include "../application_owner/startup_errors.hpp"
#include "../device_nbnet/device_nbnet.hpp"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace n=neptune;
namespace {
unsigned checks=0;
void require(bool value,const char* message){++checks;if(!value)throw std::runtime_error(message);}
std::string hex(const void* data,std::size_t size){
    static constexpr char digits[]="0123456789abcdef";
    const auto* bytes=static_cast<const unsigned char*>(data);std::string text;
    for(std::size_t i=0;i<size;++i){text+=digits[bytes[i]>>4];text+=digits[bytes[i]&15];}return text;
}
struct Failure {
    n::messages::State state{};n::messages::Api api;std::uint32_t language=0;
    n::application::StartupError error{};
    static DWORD WINAPI entry(void* p){auto& f=*static_cast<Failure*>(p);
        n::application::fail_startup(n::messages::view(f.state),f.api,f.language,f.error);
    }
};
std::vector<std::uint8_t> sent;
int WSAAPI capture(SOCKET,const char* bytes,int size,int,const sockaddr*,int){
    sent.assign(bytes,bytes+size);return size;
}
}
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("existing private-output directory");
    char host[256]{};DWORD length=sizeof(host);
    require(GetComputerNameA(host,&length)&&!std::strcmp(host,"PC-20260922EB2"),"EB2 only");
    const std::filesystem::path output=argv[1];
    require(std::filesystem::is_directory(output),"private output exists");
    const auto iv=n::application::make_local_device_iv(),reply_iv=n::application::make_local_device_iv();
    require(iv!=reply_iv,"independent system-generated protocol IVs");
    const auto key="Software\\NeptuneRecoveryTests\\LocalStartup-"+std::to_string(GetCurrentProcessId());
    n::application::NativeServices platform(output.string(),"local_startup_native_probe.exe",iv,
        {HKEY_CURRENT_USER,key,key+"\\Microsoft"});
    const auto api=platform.services();
    require(&api.device_iv==&iv,"native services keep the actual stable IV owner");
    std::ofstream report(output/"messages.json");report<<'[';unsigned ordinal=0;
    const char16_t* const* tables[]{n::application::startup_text::same_device,
        n::application::startup_text::kernel_failed,n::application::startup_text::embree_failed};
    for(unsigned error=0;error<3;++error)for(unsigned language=0;language<13;++language){
        Failure f;f.api=api.messages;f.error=static_cast<n::application::StartupError>(error);f.language=language;
        const auto thread=CreateThread(nullptr,0,Failure::entry,&f,0,nullptr);
        require(thread&&WaitForSingleObject(thread,5000)==WAIT_OBJECT_0,"startup thread exits, not infinite Sleep");
        DWORD exit=STILL_ACTIVE;require(GetExitCodeThread(thread,&exit)&&exit==0,"original thread exit status zero");
        CloseHandle(thread);
        const auto* node=f.state.head;const auto* text=tables[error][language];
        const auto bytes=(std::char_traits<char16_t>::length(text)+1)*sizeof(char16_t);
        require(node&&node->kind==1&&node->text_bytes==bytes&&!std::memcmp(node->text,text,bytes),"original full localized text and error kind");
        require(f.state.active&&!f.state.exit_requested&&!node->accept&&!node->cancel&&
            !node->seconds&&!node->confirmation&&!node->next,"original persistent nonconfirmation message state");
        if(ordinal++)report<<',';
        report<<"{\"error\":"<<error<<",\"language\":"<<language<<",\"text_utf16\":\""<<hex(node->text,bytes)
            <<"\",\"thread_exit\":"<<exit<<'}';
        api.messages.release(api.messages.user,node->text);
        api.messages.release(api.messages.user,f.state.head);
    }
    report<<"]\n";report.close();
    n::devices::Transport transport{};n::devices::Exchange exchange{};
    n::devices::Counter clock{platform.divisor()};n::devices::nbnet::State state{};
    n::devices::nbnet::Sender sender{transport,exchange,clock,iv,capture};
    require(n::devices::nbnet::initialize(state,"12345678",sender)==0,"actual NBNet initialization path");
    require(sent.size()==32&&!std::memcmp(sent.data(),iv.data(),iv.size()),"original envelope carries locally generated IV");
    std::array<std::uint8_t,136> plain{};
    require(n::recovered::crypto::aes128_cbc_decrypt_envelope(sent.data(),static_cast<int>(sent.size()),state.key.data(),plain.data())==7&&
        !std::memcmp(plain.data(),state.command.data(),7),"exact original command recovered using envelope IV");
    require(n::devices::nbnet::move(state,17,23,sender)==0&&sent.size()==32&&!std::memcmp(sent.data(),iv.data(),iv.size()),
        "later device command keeps the process-lifetime IV");
    std::array<std::uint8_t,136> reply{};const auto reply_size=n::recovered::crypto::aes128_cbc_encrypt_envelope(
        state.command.data(),7,state.key.data(),reply_iv.data(),reply.data());
    n::devices::nbnet::ParseScratch scratch{};
    require(reply_size==32&&n::devices::nbnet::parse_reply(state,reply.data(),reply_size,scratch)==1,
        "reply parser uses reply envelope IV, not sender's IV");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"localized_thread_exits\":"<<ordinal
        <<",\"actual_system_rng\":true,\"actual_nbnet_codec\":true,\"network_sent\":false,\"physical_device\":false,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
