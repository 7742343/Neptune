#include "persistent_messages.hpp"
#include "../text_format/text_format.hpp"
#include <cstring>

namespace neptune::messages {
void enqueue(View s,const Api& api,const char16_t* text,std::int32_t length,
             std::uint8_t kind,std::int32_t seconds,std::uint8_t confirmation,
             Action accept,Action cancel,std::int32_t choice) {
    const auto bytes=static_cast<std::size_t>(static_cast<std::int64_t>(length)*2+2);
    auto* node=static_cast<Node*>(api.allocate(api.user,sizeof(Node)));
    node->text_bytes=static_cast<std::uint32_t>(bytes);
    node->text=static_cast<char16_t*>(api.allocate(api.user,bytes));
    std::memcpy(node->text,text,bytes);
    node->kind=kind;
    std::memset(node->interaction,0,sizeof(node->interaction));
    node->seconds=seconds;
    node->started=seconds>0?api.clock(api.user):0;
    node->confirmation=confirmation;node->choice=choice;
    node->accept=accept;node->cancel=cancel;
    api.enter(api.user);
    node->next=s.head;
    s.head=node;s.active=1;
    api.leave(api.user);
}
void post(View s,const Api& api,std::uint8_t kind,const char16_t* format,const std::uint64_t* args) {
    char16_t buffer[3072];
    const auto length=neptune::text::format(buffer,format,args);
    enqueue(s,api,buffer,static_cast<std::int32_t>(length),kind,0,0,nullptr,nullptr,0);
}
void confirm(View s,const Api& api,std::int32_t seconds,Action accept,Action cancel,
             std::int32_t choice,const char16_t* format,const std::uint64_t* args) {
    char16_t buffer[3072];
    const auto length=neptune::text::format(buffer,format,args);
    enqueue(s,api,buffer,static_cast<std::int32_t>(length),0,seconds,1,accept,cancel,choice);
}
void enqueue(State& s,const Api& api,const char16_t* text,std::int32_t length,
             std::uint8_t kind,std::int32_t seconds,std::uint8_t confirmation,
             Action accept,Action cancel,std::int32_t choice){
    enqueue(view(s),api,text,length,kind,seconds,confirmation,accept,cancel,choice);
}
void post(State& s,const Api& api,std::uint8_t kind,const char16_t* format,const std::uint64_t* args){
    post(view(s),api,kind,format,args);
}
void confirm(State& s,const Api& api,std::int32_t seconds,Action accept,Action cancel,
             std::int32_t choice,const char16_t* format,const std::uint64_t* args){
    confirm(view(s),api,seconds,accept,cancel,choice,format,args);
}
void post_device(void* user,std::uint8_t kind,const char16_t* text) {
    auto& b=*static_cast<Binding*>(user);post(*b.state,b.api,kind,text,nullptr);
}
}
