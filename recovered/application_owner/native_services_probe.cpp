// EB2 native-service consumer. No original binary or successful device model.
#include "native_services.hpp"
#include "../business_owner/business_owner.hpp"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <bit>
#include <fstream>
#include <set>

namespace n=neptune;
namespace {
unsigned checks=0;
void require(bool condition,const char* text){++checks;if(!condition)throw std::runtime_error(text);}
struct LogProducer {n::application::LocalDiagnostics* log;unsigned id;};
DWORD WINAPI write_log(void* user){
    auto& input=*static_cast<LogProducer*>(user);
    for(unsigned index=0;index<32;++index){
        const std::uint64_t args[]={input.id,index,0xffffffffu,std::bit_cast<std::uint64_t>(1.25),
            reinterpret_cast<std::uintptr_t>(u"Local")};
        input.log->emit("worker=%u seq=%02u signed=%d real=%.2f wide=%S",args);
    }
    return 0;
}
}
int main(int argc,char** argv){try{
    require(argc==3,"mode output-directory");
    char host[256]{};DWORD length=sizeof(host);
    require(GetComputerNameA(host,&length)&&std::string(host)=="PC-20260922EB2","EB2 execution identity");
    const std::string mode=argv[1];const std::filesystem::path directory=argv[2];
    require(std::filesystem::is_directory(directory),"existing case output");
    const auto key="Software\\NeptuneRecoveryTests\\NativeServices-"+std::to_string(GetCurrentProcessId());
    std::array<std::uint8_t,16> iv{}; // device calls are not made in this test
    n::application::NativeServices platform(directory.string(),"native_services_probe.exe",iv,
        {HKEY_CURRENT_USER,key,key+"\\Microsoft"});
    const auto services=platform.services();
    require(platform.heap()!=GetProcessHeap()&&platform.divisor()>0,"original private heap and real QPC");
    std::uint8_t mode_flag=0,draw=0,timing=0,escape=0,rank=0;
    std::uint32_t blocker=0;float x=0,y=0;std::uint16_t previous=0;
    n::business_owner::Globals globals{mode_flag,draw,blocker,x,y,timing,escape,previous,rank};
    auto business=std::make_unique<n::business_owner::Owner>();
    auto app=std::make_unique<n::application::Owner>(services,business->application_bindings(globals),directory.string());
    platform.bind(*app);
    require(&app->shutdown_flags==&platform.shutdown_flags(),"bootstrap and app share shutdown-once flag");
    require(!app->initialization.local_ready.load()&&!app->initialization.event,"native binding does not announce startup");
    app->settings.language_id=1;
    if(mode=="oom"){
        // Impossible-size allocation fails immediately; no memory exhaustion.
        services.memory.allocate(services.memory.user,std::numeric_limits<std::size_t>::max());
        throw std::runtime_error("OOM terminal returned");
    }
    if(mode=="render"){
        app->create_startup_event();n::render_session::report(app->initialization,6,1234);
        throw std::runtime_error("render terminal returned");
    }
    require(mode=="normal","known test mode");
    auto& diagnostic=platform.diagnostics();
    require(diagnostic.enabled()&&!std::filesystem::exists(diagnostic.path()),"original lazy local log file");
    std::array<LogProducer,4> producers{};std::array<HANDLE,4> writers{};
    for(unsigned i=0;i<4;++i){producers[i]={&diagnostic,i};writers[i]=CreateThread(nullptr,0,write_log,&producers[i],0,nullptr);require(writers[i],"real diagnostic producer thread");}
    require(WaitForMultipleObjects(4,writers.data(),TRUE,10000)==WAIT_OBJECT_0,"bounded diagnostic producer join");
    for(auto writer:writers)CloseHandle(writer);
    diagnostic.finish();require(!diagnostic.enabled(),"drained local log worker");
    std::ifstream logged(diagnostic.path(),std::ios::binary);require(bool(logged),"actual local log file created");
    std::set<std::string> lines;std::string line;unsigned log_lines=0;
    while(std::getline(logged,line)){
        require(line.size()>15&&line[0]=='['&&line[3]==':'&&line[6]==':'&&line[9]=='.'
            &&line[13]==']'&&line[14]==' '&&line.find('\0')==std::string::npos&&line.back()!='\r',"original timestamp and LF-only wire bytes");
        require(lines.insert(line.substr(15)).second,"diagnostic FIFO emits no duplicate");++log_lines;
    }
    require(log_lines==128,"all four real producer streams retained");
    for(unsigned producer=0;producer<4;++producer)for(unsigned index=0;index<32;++index){
        const auto expected="worker="+std::to_string(producer)+" seq="+(index<10?"0":"")+std::to_string(index)
            +" signed=-1 real=1.25 wide=Local";
        require(lines.contains(expected),"actual file uses original ANSI numeric and UTF16 argument dialect");
    }
    auto* allocation=static_cast<std::uint8_t*>(services.memory.allocate(services.memory.user,64));
    require(allocation&&HeapValidate(platform.heap(),0,allocation),"actual private-heap allocation");
    for(unsigned i=0;i<64;++i)allocation[i]=static_cast<std::uint8_t>(i);
    allocation=static_cast<std::uint8_t*>(platform.resize(allocation,8192));
    require(HeapValidate(platform.heap(),0,allocation),"same heap after resize");
    for(unsigned i=0;i<64;++i)require(allocation[i]==i,"reallocation preserves input");
    services.memory.release(services.memory.user,allocation);
    HKEY created=nullptr;DWORD disposition=0;
    require(RegCreateKeyExA(HKEY_CURRENT_USER,key.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&created,&disposition)==ERROR_SUCCESS
        &&disposition==REG_CREATED_NEW_KEY,"fresh private registry");RegCloseKey(created);
    require(RegCreateKeyExA(HKEY_CURRENT_USER,(key+"\\Microsoft").c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&created,&disposition)==ERROR_SUCCESS,"second registry area");RegCloseKey(created);
    for(const auto area:{n::recovered::RegistryArea::neptune,n::recovered::RegistryArea::microsoft}){
        const std::uint32_t value=area==n::recovered::RegistryArea::neptune?0x12345678:0x9abcdef0;
        require(n::recovered::write_binary_setting_inferred(services.registry,area,"probe",&value,4),"real registry write");
        std::uint32_t read=0;
        require(n::recovered::read_binary_setting_inferred(services.registry,area,"probe",&read,4,true)&&read==value,"real registry read and routing");
        require(services.registry.delete_value(services.registry.context,area,"probe")==ERROR_SUCCESS,"real registry delete");
    }
    const auto file=(directory/"native-file.bin").string();
    const std::array<std::uint8_t,7> bytes{0,1,0x7f,0x80,0xff,4,0};
    require(n::config::write_whole_file(services.files,file.c_str(),bytes.data(),bytes.size()),"actual file write");
    std::uint8_t* data=nullptr;std::uint32_t size=0;
    require(n::config::read_whole_file(services.files,file.c_str(),false,data,size)&&size==bytes.size()
        &&std::equal(bytes.begin(),bytes.end(),data),"actual file read");
    require(HeapValidate(platform.heap(),0,data),"file allocations use same private heap");
    services.files.release(services.files.context,data);services.files.remove(services.files.context,file.c_str());
    require(app->initialize_local()==n::startup_local::FontStatus::ready&&!app->font.bytes.empty(),"actual local language/font startup");
    require(app->initialization.event&&!app->initialization.local_ready.load(),"local font startup preserves business-ready order");
    n::render_runtime::Environment environment{};platform.bind_render_environment(environment);
    require(environment.counter.query&&environment.render.window.create&&environment.status_lock.enter
        &&environment.resources.language_lock.enter,"actual render OS services");
    const std::uint64_t arguments[]={41};
    n::messages::post(app->message_view(),services.messages,0,u"native %u",arguments);
    require(app->message_head&&std::u16string(app->message_head->text)==u"native 41","actual persistent message consumer");
    require(app->message_head->started==0,"ordinary messages retain original zero timestamp");
    const auto before=services.messages.clock(services.messages.user);
    n::messages::confirm(app->message_view(),services.messages,5,nullptr,nullptr,1,u"timed %u",arguments);
    const auto after=services.messages.clock(services.messages.user);
    require(app->message_head->started>=before&&app->message_head->started<=after,"message clock is canonical QPC units");
    n::notifications::push(app->notification_view(),services.notices,u"notice %u",arguments);
    require(app->notices.allocated>0,"actual notice allocation");
    business->local.initialize({services.memory.user,services.memory.allocate,services.memory.release});
    business->local.enqueue(41,2);
    require(business->local.requests.head&&business->local.requests.head->identifier==41,"actual local queue on native heap");
    require(HeapValidate(platform.heap(),0,business->local.flags()),"identity table uses native heap");
    require(!app->initialization.local_ready.load(),"platform never writes ready as a shortcut");
    while(app->message_head){auto* node=app->message_head;app->message_head=node->next;
        services.memory.release(services.memory.user,node->text);services.memory.release(services.memory.user,node);}
    for(auto& notice:app->notices.entries)if(notice.text)services.notices.release(services.notices.context,notice.text);
    const auto font_bytes=app->font.bytes.size();app.reset();business.reset();
    require(HeapValidate(platform.heap(),0,nullptr),"heap consistent after real consumers released");
    require(RegDeleteTreeA(HKEY_CURRENT_USER,key.c_str())==ERROR_SUCCESS,"private registry cleanup");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"font_bytes\":"<<font_bytes
        <<",\"private_heap\":true,\"native_files_registry_locks_clock\":true,\"local_diagnostic_lines\":"<<log_lines
        <<",\"real_log_producer_threads\":4,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
