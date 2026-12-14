#include "device_runtime.hpp"

namespace neptune::devices::native_runtime {
Owner::Owner(const Inputs& in)
    :inputs_(in),clock_{in.ticks_per_ms},environment_{this,toast,launch},
     network_context_{runtime_,exchange_,kmnet_,clock_,environment_,in.host,in.processes,this,message,&in.notification_pending},
     nbnet_context_{runtime_,exchange_,nbnet_,clock_,environment_,in.iv,in.host,this,message,&in.notification_pending},
     dhz_context_{runtime_,exchange_,dhz_,clock_,environment_},
     serial_context_{runtime_,exchange_,serial_,clock_,environment_,this,message,&in.notification_pending,
        {},{},&open_serial,{},0,0,0,{}},
     coordinator_{runtime_,settings_,environment_,in.store,network_context_,nbnet_context_,dhz_context_,serial_context_} {
    runtime_.ticks_per_ms=in.ticks_per_ms;
    runtime_.language_source=&in.language;
    reset_dispatch(runtime_.driver);
}
void Owner::toast(void* p,const char16_t* text,const std::uint64_t* args,std::uint32_t count) {
    auto& in=static_cast<Owner*>(p)->inputs_;
    in.toast(in.notification_user,text,args,count);
}
void Owner::message(void* p,std::uint8_t severity,const char16_t* text) {
    auto& in=static_cast<Owner*>(p)->inputs_;
    in.message(in.notification_user,severity,text);
}
bool Owner::read(void* p,const char* key,void* data,std::uint32_t size,bool exact) {
    auto& store=static_cast<Owner*>(p)->inputs_.store;
    return store.read(store.user,key,data,size,exact);
}
std::uintptr_t Owner::create_thread(LPTHREAD_START_ROUTINE entry,void* p) {
    DWORD id=0; // Original B2308 always passes a local DWORD to CreateThread.
    return reinterpret_cast<std::uintptr_t>(CreateThread(nullptr,0,entry,p,0,&id));
}
std::uintptr_t Owner::launch_connect(void* p,std::uint8_t initial) {
    auto& owner=*static_cast<Owner*>(p);
    owner.connection_initial_=initial;
    return create_thread(connect_entry,p);
}
std::uintptr_t Owner::launch(void* p,ThreadKind kind,Reconnect callback,void* user) {
    auto& owner=*static_cast<Owner*>(p);
    if(kind==ThreadKind::movement_test)return create_thread(movement_entry,p);
    owner.reconnect_callback_=callback;
    owner.reconnect_user_=user;
    return create_thread(reconnect_entry,p);
}
DWORD WINAPI Owner::connect_entry(void* p) {
    auto& owner=*static_cast<Owner*>(p);
    const auto initial=owner.connection_initial_;
    return coordinator::run(owner.coordinator_,initial);
}
DWORD WINAPI Owner::movement_entry(void* p) {
    auto& owner=*static_cast<Owner*>(p);
    return movement_worker(owner.runtime_,owner.environment_);
}
DWORD WINAPI Owner::reconnect_entry(void* p) {
    auto& owner=*static_cast<Owner*>(p);
    const auto callback=owner.reconnect_callback_;
    auto* user=owner.reconnect_user_;
    return reconnect_worker(owner.runtime_,owner.environment_,callback,user);
}
ConnectionEnvironment Owner::connection_environment() noexcept {return {this,read,launch_connect};}
void Owner::connect() {request_connection(runtime_,settings_,environment_,connection_environment());}
void Owner::test_movement() {request_movement_test(runtime_,environment_);}
}
