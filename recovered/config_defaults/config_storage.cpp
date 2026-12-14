#include "config_storage.hpp"
namespace neptune::config {
bool read_whole_file(const FileApi& api,const void* path,bool wide,std::uint8_t*& output,std::uint32_t& length) {
    auto file=api.open(api.context,path,wide,false);
    if(file==invalid_file)return false;
    std::uint8_t* buffer=nullptr;
    bool success=false;
    std::uint64_t size=0;
    if(api.size(api.context,file,&size) && (size>>32)==0) {
        const auto count=static_cast<std::uint32_t>(size);
        buffer=api.allocate(api.context,count);
        std::uint32_t done=0;
        while(done<count) {
            std::uint32_t got=0;
            if(!api.read(api.context,file,buffer+done,count-done,&got) || got==0)break;
            done+=got;
        }
        if(done==count){output=buffer;length=count;success=true;}
    }
    api.close(api.context,file);
    if(!success && buffer)api.release(api.context,buffer);
    return success;
}
bool write_whole_file(const FileApi& api,const char* path,const void* data,std::uint32_t size) {
    auto file=api.open(api.context,path,false,true);
    if(file==invalid_file)return false;
    const auto* bytes=static_cast<const std::uint8_t*>(data);
    bool success=true;
    std::uint32_t done=0;
    while(done<size) {
        std::uint32_t put=0;
        if(!api.write(api.context,file,bytes+done,size-done,&put) || put==0){success=false;break;}
        done+=put;
    }
    api.close(api.context,file);
    if(!success)api.remove(api.context,path);
    return success;
}
namespace {
struct OwnedBuffer {
    const FileApi& api;
    std::uint8_t* ptr=nullptr;
    ~OwnedBuffer(){if(ptr)api.release(api.context,ptr);}
};
}
bool read_file_setting(LocalStore& store,const char* name,void* output,std::uint32_t capacity,bool exact) {
    const auto path=store.directory+"\\Neptune.conf";
    OwnedBuffer bytes{store.files};std::uint32_t size=0;
    if(!read_whole_file(store.files,path.c_str(),false,bytes.ptr,size))return false;
    return read_record({bytes.ptr,size},name,output,capacity,exact);
}
bool write_file_setting(LocalStore& store,const char* name,const void* input,std::uint32_t size) {
    const auto path=store.directory+"\\Neptune.conf";
    OwnedBuffer bytes{store.files};std::uint32_t old_size=0;
    if(!read_whole_file(store.files,path.c_str(),false,bytes.ptr,old_size))old_size=0;
    auto result=rewrite_record({bytes.ptr,old_size},name,{static_cast<const std::uint8_t*>(input),size});
    return write_whole_file(store.files,path.c_str(),result.data(),static_cast<std::uint32_t>(result.size()));
}
namespace {
LocalStore& store(void* p){return *static_cast<LocalStore*>(p);}
std::uint8_t* allocate(void* p,std::size_t size){auto& a=store(p).files;return a.allocate(a.context,size);}
void release(void* p,std::uint8_t* b){auto& a=store(p).files;a.release(a.context,b);}
bool read_file(void* p,const char* n,void* d,std::uint32_t z,bool exact){return read_file_setting(store(p),n,d,z,exact);}
bool write_file(void* p,const char* n,const void* d,std::uint32_t z){return write_file_setting(store(p),n,d,z);}
bool read_registry(void* p,const char* n,void* d,std::uint32_t z,bool exact){
    return recovered::read_binary_setting_inferred(store(p).registry,recovered::RegistryArea::neptune,n,d,z,exact);
}
bool write_registry(void* p,const char* n,const void* d,std::uint32_t z){
    return recovered::write_binary_setting_inferred(store(p).registry,recovered::RegistryArea::neptune,n,d,z);
}
void delete_registry(void* p,const char* n){auto& e=store(p).registry;e.delete_value(e.context,recovered::RegistryArea::neptune,n);}
void notify(void* p,const char16_t* text){auto& s=store(p);s.notify(s.notification_context,text);}
}
ControllerEnvironment make_local_environment(LocalStore& s) {
    return {{&s,original_probe_limit,allocate,release,read_file,read_registry,write_registry},write_file,delete_registry,notify};
}
} // namespace neptune::config
