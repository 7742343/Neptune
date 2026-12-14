#include "notifications_win32.hpp"
#include "../config_defaults/win32_storage.hpp"
#include <atomic>
#include <cstring>
#include <iostream>
#include <new>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
namespace N=neptune::notifications;
namespace C=neptune::config;
static std::vector<std::string> checks;
static void check(bool result,const char* what){if(!result)throw std::runtime_error(what);checks.emplace_back(what);}
[[noreturn]] static void test_oom(std::size_t){throw std::bad_alloc();}
int main(int argc,char** argv){
    char host[256]{};DWORD n=sizeof(host);GetComputerNameA(host,&n);
    if(std::strcmp(host,"PC-20260922EB2") || argc!=2)return 2;
    const std::string root=argv[1];if(root.rfind("D:\\Cases\\neptune1111d-source-eb2-20261113\\",0)!=0)return 3;
    const std::string keyname="SOFTWARE\\NeptuneRecoveryTests\\Notifications-"+std::to_string(GetCurrentProcessId());
    bool owned=false;
    try{
        check(CreateDirectoryA(root.c_str(),nullptr)!=0,"new isolated file directory");
        HKEY key=nullptr;DWORD disposition=0;
        check(RegCreateKeyExA(HKEY_CURRENT_USER,keyname.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&key,&disposition)==ERROR_SUCCESS,"create isolated registry key");RegCloseKey(key);
        check(disposition==REG_CREATED_NEW_KEY,"test registry key ownership");owned=true;
        C::Win32StorageContext ctx{GetProcessHeap(),HKEY_CURRENT_USER,keyname.c_str(),test_oom};
        auto files=C::make_win32_file_api(ctx);N::State state;state.now=123456789;
        auto memory=N::make_win32_memory(files);N::ConfigBinding binding{&state,memory};
        C::LocalStore store{files,C::make_win32_config_registry(ctx),root,&binding,N::notify_config};
        auto env=C::make_local_environment(store);C::Controller controller{};
        for(std::size_t i=0;i<controller.storage.values.size();++i)controller.storage.values[i]=static_cast<std::uint8_t>(i*17+3);
        C::register_tables(controller.tables,controller.storage,env.tables);
        C::initialize_selection(controller.ar,controller.items,controller.ar_keys,controller.item_keys,controller.ar_key_count,controller.item_key_count);
        C::load_presets(controller,1,env);C::flush_changes(controller,env);
        C::export_presets(controller,1,env);
        check(state.allocated==1 && state.next==1,"config export enqueues real allocated entry");
        check(std::u16string(state.entries[0].text)==u"Config file saved","original export text in queue");
        check(state.entries[0].time==state.now && state.entries[0].pending==0,"export queue timestamp");
        const auto expected=controller.storage.values;
        for(auto& v:controller.storage.values)v^=0x5a;
        C::import_presets(controller,1,env);
        check(state.allocated==2 && state.next==2,"config import enqueues second entry");
        check(std::u16string(state.entries[1].text)==u"Config file read","original import text in queue");
        bool restored=true;const C::Table* active[]={&controller.tables.esp,&controller.tables.ar[0],&controller.tables.items[0],&controller.tables.advanced};
        for(const auto* table:active)for(unsigned i=0;i<256;++i){const auto& slot=table->slots[i];if(slot.occupied && (slot.width==1 || slot.width==2)){
            const auto offset=table->bindings[i]-controller.storage.values.data();
            if(std::memcmp(controller.storage.values.data()+offset,expected.data()+offset,slot.width)!=0)restored=false;}}
        check(restored,"real import restores all active configuration fields");
        state.pending=1;N::notify_config(&binding,u"\u672c\u5730\u914d\u7f6e");
        check(state.entries[2].pending==1 && state.entries[2].time==0,"pending display stores original state");
        check(std::u16string(state.entries[2].text)==u"\u672c\u5730\u914d\u7f6e","UTF-16 config message preserved");state.pending=0;
        std::atomic<bool> go{false};std::vector<std::thread> producers;
        for(unsigned t=0;t<4;++t)producers.emplace_back([&,t]{while(!go.load(std::memory_order_acquire))std::this_thread::yield();for(unsigned i=0;i<25;++i){std::uint64_t args[]={t,i};N::push(state,memory,u"T%u:%u",args);}});
        go.store(true,std::memory_order_release);for(auto& worker:producers)worker.join();
        check(state.allocated==20 && state.next==3,"four producers complete 100 messages through original ring order");
        check(state.lock.load()==0,"real concurrent queue unlocks");
        std::set<std::u16string> messages;bool valid=true;
        for(const auto& entry:state.entries){std::u16string s(entry.text);messages.insert(s);if(s.size()<4 || s[0]!=u'T' || s[1]<u'0' || s[1]>u'3' || s[2]!=u':' || entry.bytes!=s.size()*2+2 || entry.pending || entry.time!=state.now)valid=false;}
        check(valid && messages.size()==20,"remaining 20 messages are unique complete records with original metadata");
        // Force every entry onto its original expiry branch; no rendering stub
        // is needed or invoked for this state.
        state.now+=0x5f60810;N::RenderApi no_drawing{};N::Style no_style{};
        N::render(state,memory,no_style,no_drawing);
        check(state.allocated==0 && state.lock.load()==0,"original expiry path frees all real heap buffers");
        bool empty=true;for(const auto& entry:state.entries)empty=empty && entry.text==nullptr;
        check(empty,"expired entry pointers cleared");
        check(RegDeleteTreeA(HKEY_CURRENT_USER,keyname.c_str())==ERROR_SUCCESS,"remove only owned registry test key");owned=false;
        std::cout<<"{\"execution_vm\":\""<<host<<"\",\"checks\":"<<checks.size()<<",\"failures\":0,\"real_file_registry_heap_sleep\":true,\"concurrent_source_queue\":true,\"actual_rendering\":false,\"whole_program_acceptance\":false,\"passed\":[";
        for(std::size_t i=0;i<checks.size();++i){if(i)std::cout<<',';std::cout<<'"'<<checks[i]<<'"';}std::cout<<"]}\n";return 0;
    }catch(const std::exception& e){if(owned)RegDeleteTreeA(HKEY_CURRENT_USER,keyname.c_str());std::cerr<<e.what()<<'\n';return 1;}
}
