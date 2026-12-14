#include "auxiliary_task_advance.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace neptune::auxiliary_task_advance {
namespace {
using frame_reads::load;using frame_reads::store;
template<class T>T value(const Identity& n,std::size_t offset){T out;std::memcpy(&out,reinterpret_cast<const std::uint8_t*>(&n)+offset,sizeof(out));return out;}
template<class T>void write(business::Actor& n,std::size_t offset,T v){std::memcpy(reinterpret_cast<std::uint8_t*>(&n)+offset,&v,sizeof(v));}
std::size_t bucket(std::uint64_t address){return (((address>>3)*0xfffffff97f4a7c15ull)>>32)&63;}
std::int32_t signed32(std::uint32_t v){std::int32_t result;std::memcpy(&result,&v,4);return result;}
constexpr char16_t missing_text[]=u"PS not found: PS=%llX CID=%d";
}
const char16_t* missing_identity_message(){return missing_text;}
Identity* lookup_id(object_task_reset::State& state,std::uint32_t key){
    if(!key)return nullptr;
    for(auto* n=state.first+(key&127);n;n=n->next){
        if(!n->key)return nullptr;
        if(n->key!=key)continue;
        auto* identity=reinterpret_cast<Identity*>(static_cast<std::uintptr_t>(n->value));
        return identity&&value<std::uint8_t>(*identity,12)?identity:nullptr;
    }
    return nullptr;
}
business::Actor* lookup_actor(business::ActorTable& table,std::uint64_t address){
    for(auto* n=table.buckets+bucket(address);n;n=n->next)
        if(n->active&&business::field<std::uint64_t>(*n,8)==address)return n;
    return nullptr;
}
void insert_actor(business::ActorTable& table,const Node& input,float scale,std::int64_t now,const Memory& memory){
    auto* n=table.buckets+bucket(load<std::uint64_t>(input,0));
    while(n->active){
        if(!n->next){n->next=static_cast<business::Actor*>(memory.allocate(memory.user,sizeof(business::Actor)));n->next->active=0;n->next->next=nullptr;}
        n=n->next;
    }
    n->active=1;write<std::uint8_t>(*n,0x1b8,0);
    std::memcpy(reinterpret_cast<std::uint8_t*>(n)+8,input.bytes.data(),0x80);
    write<std::uint8_t>(*n,0x8e,0);write<std::uint8_t>(*n,0x89,0);
    write<std::uint16_t>(*n,0x98,0);write<std::uint16_t>(*n,0x9b,0);write<std::uint16_t>(*n,0xa9,0);
    write<std::uint8_t>(*n,0xab,0);write<std::uint32_t>(*n,0xac,0);write<std::uint64_t>(*n,0xb0,0);
    write<std::uint64_t>(*n,0x90,0);write<std::uint64_t>(*n,0x150,0);write<std::uint64_t>(*n,0x158,0);
    write<std::uint64_t>(*n,0xa0,0);write<std::uint8_t>(*n,0xa8,0);write<std::uint64_t>(*n,0x170,0);
    write(*n,0x258,now);write<std::uint64_t>(*n,0x268,0);write<std::uint8_t>(*n,0x1ac,0);
    const float scaled=_mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(scale),_mm_set_ss(0.05f)));
    write<std::uint16_t>(*n,0x19e,0);write<std::uint64_t>(*n,0x188,0);write<std::uint32_t>(*n,0x190,0);
    write(*n,0x250,scaled);write<std::uint64_t>(*n,0x1a0,0);write<std::uint8_t>(*n,0x19d,0);
    write<std::uint8_t>(*n,0x134,0);write<std::uint32_t>(*n,0x138,0);write<std::uint64_t>(*n,0x140,0);write<std::uint64_t>(*n,0x270,0);
    if(business::field<std::uint8_t>(*n,0x1b)){write<std::uint64_t>(*n,0x160,0);write<std::uint32_t>(*n,0x168,0xffffffffu);}
}
std::uint8_t advance(auxiliary_tasks::State& tasks,object_task_reset::State& identities,
                     business::ActorTable& actors,frame_reads::State& frame,State& state,
                     std::uint8_t& completed,const Memory& memory,const Notice& notice,
                     const recovered::StartupEnvironment& registry){
    if(!tasks.phase){tasks.phase=1;return 0;}
    if(tasks.phase!=1){completed=1;return 1;}
    auto& node=*tasks.due[signed32(tasks.index)];
    if(!load<std::uint8_t>(node,0x11))store<std::uint64_t>(node,0,0);
    else if(!load<std::uint8_t>(node,0x1b)){
        Identity* identity=nullptr;
        if(!load<std::uint8_t>(node,0x19)){
            bool found=false;
            if(const auto address=load<std::uint64_t>(node,0x38)){
                identity=identity_task_stages::lookup(identities,address);
                found=identity&&value<std::uint8_t>(*identity,12);
            }
            if(!found){
                identity=lookup_id(identities,load<std::uint32_t>(node,0x20));
                found=identity&&value<std::uint8_t>(*identity,12);
                if(found)store(node,0x38,identity->key);
                else if(state.diagnostic)notice.publish(notice.user,missing_text,load<std::uint64_t>(node,0x38),load<std::uint32_t>(node,0x20));
            }
            if(!load<std::uint8_t>(node,0x13)&&found){
                const auto team=value<std::uint32_t>(*identity,0x48);
                if(team-1u<=199){store(node,0x50,team);store(node,0x58,value<std::uint32_t>(*identity,0x10));}
            }
        }
        if(auto* actor=lookup_actor(actors,load<std::uint64_t>(node,0))){
            if(business::field<std::uint32_t>(*actor,0x28)!=load<std::uint32_t>(node,0x20)||
               business::field<std::uint64_t>(*actor,0x50)!=load<std::uint64_t>(node,0x48)||
               business::field<std::uint32_t>(*actor,0x14)!=load<std::uint32_t>(node,0xc))write<std::uint8_t>(*actor,0x89,0);
            std::memcpy(reinterpret_cast<std::uint8_t*>(actor)+8,node.bytes.data(),0x80);
        }else insert_actor(actors,node,state.scale_74,frame.time.milliseconds,memory);
        if(!load<std::uint8_t>(node,0x13)&&load<std::uint8_t>(node,0x40)==2&&identity){
            const auto hash=value<std::uint32_t>(*identity,0x124);
            if(hash&&state.me_hash!=hash){
                state.me_hash=hash;tasks.selected=load<std::uint64_t>(node,0);
                (void)recovered::write_binary_setting_inferred(registry,recovered::RegistryArea::neptune,"me_hash",&state.me_hash,4);
            }
        }
    }
    ++tasks.index;
    if(tasks.index==std::uint32_t(tasks.due_count)){auxiliary_tasks::compact(tasks,actors,memory);completed=1;return 1;}
    tasks.phase=0;return 0;
}
}
