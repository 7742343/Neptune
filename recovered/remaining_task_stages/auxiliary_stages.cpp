#include "auxiliary_stages.hpp"
#include <cstring>

namespace neptune::remaining_task_stages {
namespace {
using frame_reads::load;using frame_reads::store;using Node=auxiliary_tasks::Node;
bool pointer(std::uint64_t value){return !(value&0xffff800000000007ull)&&(value&0x7fffffff0000ull);}
std::int32_t signed32(std::uint32_t value){std::int32_t out;std::memcpy(&out,&value,4);return out;}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t size,void* destination){
    ++r.batch.count;memory::prepare_read(&r.batch.scatter,address,size,destination,nullptr,r.system);
}
bool cached(const Node& n){return load<std::uint8_t>(n,0x11)!=0;}
void* destination(Node& n,AuxiliaryState& s,std::size_t offset){return cached(n)?s.shadow.bytes.data()+offset:n.bytes.data()+offset;}
template<class T>T value(const Node& n,const AuxiliaryState& s,std::size_t offset){return cached(n)?load<T>(s.shadow,offset):load<T>(n,offset);}
void fail(auxiliary_tasks::State& tasks,Node& n){if(cached(n))store<std::uint8_t>(n,0x1b,1);tasks.phase=1;}
bool byte_field(auxiliary_tasks::State& tasks,AuxiliaryState& s,Node& n,std::size_t offset,std::uint8_t minimum,std::uint8_t maximum,const char16_t* text,const Diagnostic& d){
    const auto candidate=value<std::uint8_t>(n,s,offset);
    if(s.diagnostic&&std::uint8_t(candidate-minimum)>std::uint8_t(maximum-minimum))d.publish(d.user,text,3,candidate,minimum,maximum);
    const auto current=value<std::uint8_t>(n,s,offset);
    if(std::uint8_t(current-minimum)>std::uint8_t(maximum-minimum)){fail(tasks,n);return false;}
    if(cached(n))store(n,offset,current);
    return true;
}
bool address_field(auxiliary_tasks::State& tasks,AuxiliaryState& s,Node& n,std::size_t offset){
    const auto current=value<std::uint64_t>(n,s,offset);
    if(!pointer(current)){fail(tasks,n);return false;}
    if(cached(n))store(n,offset,current);
    return true;
}
}

void prepare_auxiliary(auxiliary_tasks::State& tasks,AuxiliaryState& s,const frame_reads::Reader& r){
    auto& n=*tasks.due[signed32(tasks.index)];
    if(tasks.phase)return;
    const auto address=load<std::uint64_t>(n,0);
    read(r,address+0x500,8,destination(n,s,0x48));
    if(!load<std::uint8_t>(n,0x19)){
        read(r,address+0x258,1,destination(n,s,0x40));
        read(r,address+0x99c,1,destination(n,s,0x24));
        read(r,address+0x99d,1,destination(n,s,0x25));
        read(r,address+0x998,4,n.bytes.data()+0x28);
        read(r,address+0x35ca,1,destination(n,s,0x34));
        read(r,address+0x35f4,1,destination(n,s,0x2c));
        read(r,address+0x35f5,1,destination(n,s,0x2d));
        read(r,address+0x35f0,4,n.bytes.data()+0x30);
        read(r,address+0x1678,4,destination(n,s,0x5c));
        read(r,address+0x2b80,8,&s.pointer_a);
        read(r,address+0x2b90,8,&s.pointer_b);
        read(r,address+0xa48,4,destination(n,s,0x20));
    }
    if(!load<std::uint8_t>(n,0x13)){
        read(r,address+0x11bc,1,destination(n,s,0x41));
        read(r,address+0x1258,12,destination(n,s,0x50));
        read(r,address+0x2070,8,destination(n,s,0x60));
        read(r,address+0xa40,8,destination(n,s,0x68));
    }
}

void consume_auxiliary(auxiliary_tasks::State& tasks,AuxiliaryState& s,frame_reads::State& frame,const PointerTransform& t,const Diagnostic& d){
    auto& n=*tasks.due[signed32(tasks.index)];const auto time=frame.time.milliseconds;
    if(tasks.phase)return;
    if(!address_field(tasks,s,n,0x48))return;
    bool was_cached=cached(n);
    if(!load<std::uint8_t>(n,0x19)){
        if(!byte_field(tasks,s,n,0x40,1,2,u"Role: %d not in range [%d, %d]!",d))return;
        if(!byte_field(tasks,s,n,0x24,0,4,u"EnAHealthValueSelector: %d not in range [%d, %d]!",d))return;
        if(!byte_field(tasks,s,n,0x25,0,1,u"EnAHealthIsEncrypted: %d not in range [%d, %d]!",d))return;
        if(!load<std::uint8_t>(n,0x15)){
            if(!byte_field(tasks,s,n,0x2c,0,4,u"EnAGroggyHealthValueSelector: %d not in range [%d, %d]!",d))return;
            if(!byte_field(tasks,s,n,0x2d,0,1,u"EnAGroggyHealthIsEncrypted: %d not in range [%d, %d]!",d))return;
            if(!load<std::uint8_t>(n,0x15)){
                if(!byte_field(tasks,s,n,0x34,0,1,u"HealthFlag: %d not in range [%d, %d]!",d))return;
            }else store<std::uint8_t>(n,0x34,0);
        }else store<std::uint8_t>(n,0x34,0);
        if(!load<std::uint8_t>(n,0x15)){
            const auto audience=value<std::uint32_t>(n,s,0x5c);
            if(s.diagnostic&&audience>200)d.publish(d.user,u"audience: %d not in range [%d, %d]!",3,audience,0,200);
            const auto current=value<std::uint32_t>(n,s,0x5c);
            if(current>200)store<std::uint32_t>(n,0x5c,0);
            else if(cached(n))store(n,0x5c,current);
        }else store<std::uint32_t>(n,0x5c,0);
        bool valid=false;
        if(s.pointer_a){s.pointer_a=t.available?t.apply(t.user,s.pointer_a):0;valid=pointer(s.pointer_a);}
        if(!valid){
            if(s.pointer_b){
                if(!t.available)s.pointer_b=0;
                else{s.pointer_a=t.apply(t.user,s.pointer_b);s.pointer_b=s.pointer_a;valid=pointer(s.pointer_a);}
            }
            if(!valid)s.pointer_a=0;
        }
        if(!cached(n)||s.pointer_a)store(n,0x38,s.pointer_a);
        else s.pointer_a=load<std::uint64_t>(n,0x38);
        if(s.diagnostic){
            const auto id=value<std::uint32_t>(n,s,0x20);const auto kind=load<std::uint8_t>(n,0x10);
            if(kind!=14&&kind!=18&&!id)d.publish(d.user,u"ObjectType : %d CharacterId zero",1,kind,0,0);
        }
        was_cached=cached(n);
        const auto id=value<std::uint32_t>(n,s,0x20);const auto kind=load<std::uint8_t>(n,0x10);
        if(kind!=14&&kind!=18&&!id){fail(tasks,n);return;}
        if(was_cached)store(n,0x20,id);
    }else{
        store<std::uint8_t>(n,0x40,1);store<std::uint8_t>(n,0x25,0);store<std::uint8_t>(n,0x34,0);
        store<std::uint32_t>(n,0x5c,0);store<std::uint64_t>(n,0x38,0);store<std::uint32_t>(n,0x20,0);
    }
    if(!load<std::uint8_t>(n,0x13)&&
       (was_cached?load<std::uint32_t>(s.shadow,0x20):load<std::uint32_t>(n,0x20))==0&&
       (was_cached?load<std::uint32_t>(s.shadow,0x50):load<std::uint32_t>(n,0x50))==0xffffffffu){
        store<std::uint32_t>(n,0x13,1);store<std::uint8_t>(n,0x17,0);
    }
    if(load<std::uint8_t>(n,0x13)){
        store<std::uint32_t>(n,0x50,0x7fffffffu);store<std::uint8_t>(n,0x1b,0);
        if(!was_cached)store<std::uint8_t>(n,0x11,1);
        else{store<std::uint8_t>(n,0x1a,1);store(n,0x70,time);}
        tasks.phase=1;return;
    }
    const auto character=value<std::uint8_t>(n,s,0x41);
    if(s.diagnostic&&character>7)d.publish(d.user,u"characterstate: %d not in range [%d, %d]!",3,character,0,7);
    if(!cached(n)){if(load<std::uint8_t>(n,0x41)>7){tasks.phase=1;return;}}
    else if(load<std::uint8_t>(s.shadow,0x41)<8)store(n,0x41,load<std::uint8_t>(s.shadow,0x41));
    auto team=value<std::uint32_t>(n,s,0x50);if(signed32(team)>99999)team-=99999;
    if(s.diagnostic&&team>200)d.publish(d.user,u"LastTeamNum: %d not in range [%d, %d]!",3,team,0,200);
    if(!cached(n)){
        team=load<std::uint32_t>(n,0x50);if(signed32(team)>99999){team-=99999;store(n,0x50,team);}
        if(team>200){tasks.phase=1;return;}
    }else{
        team=load<std::uint32_t>(s.shadow,0x50);if(signed32(team)>99999){team-=99999;store(s.shadow,0x50,team);}
        if(team>200){fail(tasks,n);return;}
        std::memcpy(n.bytes.data()+0x50,s.shadow.bytes.data()+0x50,12);
    }
    if(!address_field(tasks,s,n,0x60)||!address_field(tasks,s,n,0x68))return;
    store<std::uint8_t>(n,0x1b,0);
    if(!cached(n))store<std::uint8_t>(n,0x11,1);
    else{store<std::uint8_t>(n,0x1a,1);store(n,0x70,time);}
}
}
