#include "win32_storage.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>
using namespace neptune::config;
static std::vector<std::string> checks;
static void check(bool ok,const char* label){if(!ok)throw std::runtime_error(label);checks.emplace_back(label);}
[[noreturn]] static void test_oom(std::size_t){throw std::bad_alloc();}
static void notification(void* p,const char16_t* s){static_cast<std::vector<std::u16string>*>(p)->emplace_back(s);}
int main(int argc,char** argv) {
    char hostname[256]{};DWORD length=sizeof(hostname);GetComputerNameA(hostname,&length);
    if(std::strcmp(hostname,"PC-20260922EB2")!=0 || argc!=2)return 2;
    const std::string root=argv[1];
    if(root.rfind("D:\\Cases\\neptune1111d-source-eb2-20261113\\",0)!=0)return 3;
    std::string regpath="SOFTWARE\\NeptuneRecoveryTests\\Storage-"+std::to_string(GetCurrentProcessId());
    bool own_key=false;
    try {
        check(CreateDirectoryA(root.c_str(),nullptr)!=0,"new isolated test directory");
        HKEY key=nullptr;DWORD disposition=0;
        check(RegCreateKeyExA(HKEY_CURRENT_USER,regpath.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&key,&disposition)==ERROR_SUCCESS,"create isolated HKCU key");
        RegCloseKey(key);
        check(disposition==REG_CREATED_NEW_KEY,"test key must be new");own_key=true;
        Win32StorageContext ctx{GetProcessHeap(),HKEY_CURRENT_USER,regpath.c_str(),test_oom};
        auto api=make_win32_file_api(ctx);
        for(std::size_t size:{std::size_t(0),std::size_t(1),std::size_t(31),std::size_t(8193)}) {
            std::vector<std::uint8_t> data(size);for(std::size_t i=0;i<size;++i)data[i]=static_cast<std::uint8_t>(i*29+7);
            auto path=root+"\\roundtrip-"+std::to_string(size)+".bin";
            check(write_whole_file(api,path.c_str(),data.data(),static_cast<std::uint32_t>(size)),"real file write");
            std::uint8_t* result=nullptr;std::uint32_t count=0;
            check(read_whole_file(api,path.c_str(),false,result,count),"real file read");
            check(count==data.size() && (count==0 || std::memcmp(result,data.data(),count)==0),"real file full byte comparison");
            api.release(api.context,result);
        }
        auto* sentinel=reinterpret_cast<std::uint8_t*>(0x12345678);std::uint32_t count=0x12345678;
        check(!read_whole_file(api,(root+"\\missing.bin").c_str(),false,sentinel,count) && sentinel==reinterpret_cast<std::uint8_t*>(0x12345678) && count==0x12345678,"missing file preserves outputs");
        const std::uint8_t data[]={1,0,2,0xff};
        check(!write_whole_file(api,(root+"\\absent\\out.bin").c_str(),data,4),"invalid parent write fails");
        const std::wstring wide=std::wstring(root.begin(),root.end())+L"\\\u914d\u7f6e-wide.bin";
        auto h=CreateFileW(wide.c_str(),GENERIC_WRITE,7,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        check(h!=INVALID_HANDLE_VALUE,"wide fixture create");DWORD n=0;check(WriteFile(h,data,4,&n,nullptr)!=0 && n==4,"wide fixture write");CloseHandle(h);
        std::uint8_t* result=nullptr;count=0;check(read_whole_file(api,wide.c_str(),true,result,count) && count==4 && std::memcmp(result,data,4)==0,"real wide path read");api.release(api.context,result);
        auto readonly=root+"\\readonly.bin";check(write_whole_file(api,readonly.c_str(),data,4),"readonly fixture initial write");
        check(SetFileAttributesA(readonly.c_str(),FILE_ATTRIBUTE_READONLY)!=0,"readonly fixture attributes");
        check(!write_whole_file(api,readonly.c_str(),data,4) && GetFileAttributesA(readonly.c_str())!=INVALID_FILE_ATTRIBUTES,"failed open does not delete existing file");
        check(SetFileAttributesA(readonly.c_str(),FILE_ATTRIBUTE_NORMAL)!=0,"restore own fixture attributes");
        std::vector<std::u16string> notifications;
        LocalStore store{api,make_win32_config_registry(ctx),root,&notifications,notification};
        auto env=make_local_environment(store);auto& t=env.tables;
        std::uint8_t out[8];std::memset(out,0xa5,sizeof(out));
        check(!t.read_registry(t.context,"missing",out,4,true) && out[0]==0xa5,"missing registry preserves output");
        check(t.write_registry(t.context,"binary",data,4),"real registry write");
        check(t.read_registry(t.context,"binary",out,4,true) && std::memcmp(out,data,4)==0 && out[4]==0xa5,"real registry exact read and tail preservation");
        std::memset(out,0xa5,sizeof(out));check(!t.read_registry(t.context,"binary",out,3,true) && out[0]==0xa5,"registry exact size mismatch");
        check(!t.read_registry(t.context,"binary",out,3,false) && out[0]==0xa5,"registry insufficient capacity");
        check(t.read_registry(t.context,"binary",out,8,false) && std::memcmp(out,data,4)==0 && out[4]==0xa5,"registry capacity read");
        check(RegSetKeyValueA(HKEY_CURRENT_USER,regpath.c_str(),"wrong_type",REG_SZ,"text",5)==ERROR_SUCCESS,"registry wrong type fixture");
        check(!t.read_registry(t.context,"wrong_type",out,8,false),"registry binary type enforced");
        check(write_file_setting(store,"alpha",data,4),"Neptune.conf first real record");
        const std::uint8_t second[]={7,8};check(write_file_setting(store,"beta",second,2),"Neptune.conf second record");
        check(write_file_setting(store,"alpha",second,2),"Neptune.conf replace real record");
        std::memset(out,0xa5,sizeof(out));check(read_file_setting(store,"alpha",out,2,true) && std::memcmp(out,second,2)==0 && out[2]==0xa5,"Neptune.conf updated bytes");
        check(read_file_setting(store,"beta",out,2,true) && std::memcmp(out,second,2)==0,"Neptune.conf other record preserved");
        check(!read_file_setting(store,"alpha",out,4,true),"Neptune.conf exact size enforced");
        Controller c{};for(std::size_t i=0;i<c.storage.values.size();++i)c.storage.values[i]=static_cast<std::uint8_t>(i*17+3);
        register_tables(c.tables,c.storage,t);
        initialize_selection(c.ar,c.items,c.ar_keys,c.item_keys,c.ar_key_count,c.item_key_count);
        load_presets(c,0,env);
        check(c.ar.capacity==3 && c.items.capacity==4 && c.ar.previous==0 && c.items.previous==0,"preset initialization and real empty-registry load");
        flush_changes(c,env);
        const auto value_before=c.storage.values;
        for(auto& value:c.storage.values)value^=0x5a;
        flush_changes(c,env);
        check(t.read_registry(t.context,"pubg_esp_preset",c.tables.esp.slots.data(),2048,true),"preset real change persistence");
        const auto expected=c.storage.values;
        export_presets(c,1,env);
        check(notifications.size()==1 && notifications[0]==u"Config file saved","original export notification");
        c.storage.values=value_before;
        import_presets(c,1,env);
        check(notifications.size()==2 && notifications[1]==u"Config file read","original import notification");
        bool restored=true;
        const Table* active[]={&c.tables.esp,&c.tables.ar[0],&c.tables.items[0],&c.tables.advanced};
        for(const auto* table:active)for(unsigned i=0;i<256;++i) {
            const auto& slot=table->slots[i];if(slot.occupied && (slot.width==1 || slot.width==2)) {
                const auto off=table->bindings[i]-c.storage.values.data();
                if(std::memcmp(c.storage.values.data()+off,expected.data()+off,slot.width)!=0)restored=false;
            }
        }
        check(restored,"all active bound configuration fields restored through real file and registry");
        check(RegDeleteTreeA(HKEY_CURRENT_USER,regpath.c_str())==ERROR_SUCCESS,"remove only owned temporary registry subtree");own_key=false;
        std::cout<<"{\"execution_vm\":\""<<hostname<<"\",\"checks\":"<<checks.size()<<",\"failures\":0,\"real_win32_file_and_registry\":true,\"whole_program_acceptance\":false,\"passed\":[";
        for(std::size_t i=0;i<checks.size();++i){if(i)std::cout<<',';std::cout<<'"'<<checks[i]<<'"';}std::cout<<"]}\n";
        return 0;
    } catch(const std::exception& e) {
        if(own_key)RegDeleteTreeA(HKEY_CURRENT_USER,regpath.c_str());
        std::cerr<<"Failed after "<<checks.size()<<" checks: "<<e.what()<<"; GetLastError="<<GetLastError()<<'\n';return 1;
    }
}
