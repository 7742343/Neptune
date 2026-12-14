#include "device_coordinator.hpp"
#include <cstring>
namespace neptune::devices::coordinator {
namespace {
bool read(void* p,const char* key,void* out,std::uint32_t size,bool flag){auto& c=*static_cast<Context*>(p);return c.store.read(c.store.user,key,out,size,flag);}
bool write(void* p,const char* key,const void* data,std::uint32_t size){auto& c=*static_cast<Context*>(p);return c.store.write(c.store.user,key,data,size);}
std::int32_t network(void* p,const char* ip,const char* port,const char* key){auto& c=*static_cast<Context*>(p);return c.connect.network(c.network,ip,port,key);}
std::int32_t nbnet(void* p,const char* ip,const char* port,const char* key){auto& c=*static_cast<Context*>(p);return c.connect.nbnet(c.nbnet,ip,port,key);}
std::int32_t dhz(void* p,const char* ip,const char* port,const char* key){auto& c=*static_cast<Context*>(p);return c.connect.dhz(c.dhz,ip,port,key);}
void migrate(Context& c,const char* old_key,const char* new_key){
    if(c.store.read(c.store.user,old_key,c.scratch.legacy.data(),33,true)){
        if(!c.store.read(c.store.user,new_key,c.scratch.existing.data(),33,true))
            c.store.write(c.store.user,new_key,c.scratch.legacy.data(),33);
        c.store.erase(c.store.user,old_key);
    }
}
void cache_endpoint(Context& c){
    // The original three network transports share 28DC70/80/88. Their
    // reconstructed contexts hold equivalent copies for their reconnect entry.
    const auto* ip=reinterpret_cast<const char*>(c.settings.saved.data()+2);
    const auto* port=reinterpret_cast<const char*>(c.settings.saved.data()+18);
    const auto* key=reinterpret_cast<const char*>(c.settings.saved.data()+24);
    for(auto* out:{c.network.saved_ip.data(),c.nbnet.saved_ip.data(),c.dhz.saved_ip.data()})std::strcpy(out,ip);
    for(auto* out:{c.network.saved_port.data(),c.nbnet.saved_port.data(),c.dhz.saved_port.data()})std::strcpy(out,port);
    for(auto* out:{c.network.saved_uuid.data(),c.nbnet.saved_password.data(),c.dhz.saved_password.data()})std::strcpy(out,key);
}
}
std::uint32_t run(Context& c,std::uint8_t initial_load){
    migrate(c,"kmbox_history_KmNet100M","kmbox_history_KmboxNB_N");
    migrate(c,"kmbox_history_MT_Net","kmbox_history_MT1K_NET");
    for(unsigned round=0;;++round){
        const auto* ip=reinterpret_cast<const char*>(c.settings.saved.data()+2);
        const auto* port=reinterpret_cast<const char*>(c.settings.saved.data()+18);
        const auto* key=reinterpret_cast<const char*>(c.settings.saved.data()+24);
        const history::Io net_io{&c,read,write,network},nb_io{&c,read,write,nbnet},dhz_io{&c,read,write,dhz};
        if(network_history::try_endpoints(c.settings,net_io,c.runtime.status.value,ip,port,key,c.scratch.network)||
           history::try_endpoint(c.settings,nb_io,"kmbox_history_catbox",ip,port,key,c.scratch.nbnet)||
           history::try_endpoint(c.settings,dhz_io,"kmbox_history_dhzbox",ip,port,key,c.scratch.dhz)){
            c.settings.saved[0]=1;cache_endpoint(c);
        }else{
            c.settings.saved[0]=0;
            if(c.connect.serial(c.serial)<0)publish_status(c.runtime.status,0x700,0);
        }
        c.store.write(c.store.user,"kmboxnet_data",c.settings.saved.data(),33);
        if(!initial_load||c.runtime.status.connected||round==3)break;
        for(unsigned tick=0;tick<15&&!c.runtime.status.connected;++tick)c.environment.sleep(100);
        if(c.runtime.status.connected)break;
        disconnect(c.runtime,c.environment);
    }
    c.runtime.testing_lock.store(0);return 0;
}
}
