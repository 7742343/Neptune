#include "web_radar.hpp"
#include "original_data.hpp"
#include "../local_validation/local_validation.hpp"
#include <algorithm>
#include <cstring>
#include <cstdlib>

namespace neptune::web_radar {
namespace {
void publish(std::array<const char16_t*,13>& out,const std::array<const char16_t*,13>& text){
    for(std::size_t i=0;i<out.size();++i)
        InterlockedExchangePointer(static_cast<void* volatile*>(static_cast<void*>(&out[i])),const_cast<char16_t*>(text[i]));
}
void narrow(char* out,const char16_t* in){
    for(;;){const auto c=*in++;if(c&0xff00u)continue;if(!c)break;
        if(std::uint16_t(c-0x20u)<0x5fu)*out++=static_cast<char>(c);}
    *out=0;
}
bool prefix(const char* text,const char* word){
    auto lower=[](unsigned char c){return static_cast<unsigned char>(c>='A'&&c<='Z'?c+32:c);};
    for(;*word;++word,++text)if(!*text||lower(*text)!=lower(*word))return false;
    return true;
}
template<class T>void* bounded(T& value,std::size_t width){return width<=sizeof(value)?static_cast<void*>(&value):nullptr;}
}
State::State():status_labels(original::disconnected),button_labels(original::connect_button){}
void publish_status(State& s,std::int32_t status){
    if(s.status==status)return;
    s.status=status;
    const auto* labels=&original::disconnected;
    switch(status){
    case 2:labels=&original::connecting;break;
    case 3:labels=&original::disconnecting;break;
    case 4:labels=&original::connected;break;
    case 5:labels=&original::failed;break;
    default:break;
    }
    s.connected=status==3||status==4;
    publish(s.status_labels,*labels);
    publish(s.button_labels,s.connected?original::disconnect_button:original::connect_button);
}
void initialize(State& s,const Api& api){
    InterlockedAnd64(&s.operation,0);
    s.event=api.create_event(api.user);
    for(auto& f:s.frames){InterlockedAnd64(&f.gate,0);f.generation=0;f.data=nullptr;f.capacity=0;f.size=0;}
    publish_status(s,1);
}
void request_toggle(State& s,const Api& api){
    const auto was_connected=s.connected;
    std::array<char16_t,31> host{};std::array<char16_t,6> port{};
    if(!was_connected){
        if(!local_validation::parse_endpoint(s.address.data(),host.data(),host.size(),port.data(),port.size()))return;
        if(port[0]){auto* dst=s.port.data();const auto* src=port.data();do{*dst++=*src;}while(*src++);}
        if(!local_validation::port(s.port.data()))return;
    }
    if(InterlockedOr64(&s.operation,1)&1)return;
    if(!was_connected){narrow(s.saved.address.data(),host.data());narrow(s.saved.port.data(),s.port.data());}
    api.close(api.user,api.launch(api.user,Worker::control));
}
std::int32_t connect(State& s,const Api& api){
    publish_status(s,2);s.control=1;
    api.close(api.user,api.launch(api.user,Worker::http));
    api.wait(api.user,s.event);
    publish_status(s,s.control!=0?5:4);
    return s.control;
}
void disconnect(State& s,const Api& api){publish_status(s,3);s.control=2;api.wait(api.user,s.event);publish_status(s,1);}
void control_worker(State& s,const Api& api){
    if(!s.connected)s.saved.enabled=connect(s,api)==0;
    else{disconnect(s,api);s.saved.enabled=0;}
    api.write_setting(api.user,"radar_data_v2",&s.saved,sizeof(s.saved));
    InterlockedAnd64(&s.operation,0);
}
void saved_worker(State& s,const Api& api){
    if(s.saved.enabled)s.saved.enabled=connect(s,api)==0;
    api.write_setting(api.user,"radar_data_v2",&s.saved,sizeof(s.saved));
    InterlockedAnd64(&s.operation,0);
}
void http_worker(State& s,ActiveSource game_active,const Api& api){
    auto& h=api.http;HINTERNET session=h.open(nullptr,1,nullptr,nullptr,0),connection=nullptr;
    char* response=nullptr;bool secure=false,retried=false;
    if(!session){api.error(api.user);goto finished;}
    if(!h.timeouts(session,0,2000,5000,5000)){api.error(api.user);goto cleanup;}
    {
        const char* address=s.saved.address.data();
        if(prefix(address,"https://")){secure=true;address+=8;}
        else if(prefix(address,"http://"))address+=7;
        const auto port=static_cast<INTERNET_PORT>(std::atoi(s.saved.port.data()));
        std::array<wchar_t,36> host{};auto* dst=host.data();
        for(;;){const auto c=static_cast<signed char>(*address);
            if(c<0){address+=2;continue;}if(!c)break;
            if(static_cast<unsigned char>(c-0x20)<0x5f)*dst++=static_cast<wchar_t>(c);
            ++address;
        }
        *dst=0;connection=h.connect(session,host.data(),port,0);
    }
    if(!connection){api.error(api.user);goto cleanup;}
    for(auto& f:s.frames)if(!f.data){
        f.data=static_cast<char*>(api.allocate(api.user,0x1000));f.capacity=0x1000;std::memcpy(f.data,"{\"_\":[[",7);
    }
    {
        std::uint32_t response_capacity=41;response=static_cast<char*>(api.allocate(api.user,response_capacity));
        if(s.control==2)goto cleanup;
        do{
            std::uint64_t newest=0;Frame* held=nullptr;std::size_t selected=0;
            for(std::size_t i=0;i<s.frames.size();++i){auto& f=s.frames[i];
                if(InterlockedOr64(&f.gate,1)&1)continue;
                if(f.generation<newest){InterlockedAnd64(&f.gate,0);continue;}
                if(held)InterlockedAnd64(&held->gate,0);
                held=&f;newest=f.generation;selected=i;
            }
            auto& f=s.frames[selected];
            const auto active=game_active.load();
            if(!active||!f.size){std::memcpy(f.data+7,active?"1],[],[]]}":"0],[],[]]}",10);f.size=17;}
            const wchar_t* accepted[]={L"*/*",nullptr};
            auto request=h.request(connection,L"POST",L"/pudm",nullptr,nullptr,accepted,secure?0x800000u:0);
            bool acknowledged=false;
            if(!request)api.error(api.user);
            else{
                if(!h.send(request,L"Content-Type: application/json\r\n",32,f.data,static_cast<DWORD>(f.size),static_cast<DWORD>(f.size),0)
                    ||!h.receive(request,nullptr))api.error(api.user);
                else{
                    DWORD length=0,size=4;
                    if(!h.headers(request,0x20000005,nullptr,&length,&size,nullptr))api.error(api.user);
                    else{
                        const auto required=static_cast<std::uint32_t>(length+1);
                        if(response_capacity<required){response_capacity=required;response=static_cast<char*>(api.reallocate(api.user,response,required));}
                        std::uint32_t offset=0;
                        do{
                            DWORD available=0,read=0;
                            if(!h.available(request,&available)){api.error(api.user);break;}
                            const DWORD remaining=length-offset;
                            if(!h.read(request,response+offset,std::min(available,remaining),&read)||!read){api.error(api.user);break;}
                            offset+=read;
                        }while(offset<length);
                        response[offset]=0;acknowledged=std::strcmp(response,original::acknowledgement)==0;
                    }
                }
                h.close(request);
            }
            InterlockedAnd64(&f.gate,0);
            if(s.control==1){
                if(!acknowledged){if(!secure||retried)break;secure=false;retried=true;continue;}
                s.control=0;api.signal(api.user,s.event);
            }
            api.sleep(api.user,15);
        }while(s.control!=2);
    }
cleanup:
    h.close(session);if(connection)h.close(connection);if(response)api.release(api.user,response);
finished:
    if(static_cast<std::uint8_t>(s.control-1)<2){s.control=-1;api.signal(api.user,s.event);}
}
void* menu_field(State& s,std::uint32_t rva,std::size_t width) noexcept{
    switch(rva){
    case 0x2a5d0f:return width<=1?const_cast<std::uint8_t*>(&s.connected):nullptr;
    case 0x2a7410:return bounded(s.address,width);
    case 0x2a744e:return bounded(s.port,width);
    case 0x2a7460:return bounded(s.status_labels,width);
    case 0x2a74d0:return bounded(s.button_labels,width);
    default:return nullptr;
    }
}
}
