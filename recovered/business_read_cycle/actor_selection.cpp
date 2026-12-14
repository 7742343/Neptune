#include "actor_selection.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T get(const Actor& a,std::size_t offset){return business::field<T>(a,offset);}
template<class T>T get(const Identity& i,std::size_t offset){T value;std::memcpy(&value,reinterpret_cast<const std::uint8_t*>(&i)+offset,sizeof(value));return value;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
void choose(Actor& a,ActorSelectionContext& c,std::uint8_t kind){c.frame.selection.actor=&a;c.identity_state.selected_kind=kind;}
void counts(void* context,Actor& actor){count_actor(actor,static_cast<ActorSelectionContext*>(context)->state);}
std::uint8_t address(void* context,Actor& actor){return select_actor_address(actor,*static_cast<ActorSelectionContext*>(context));}
std::uint8_t identifier(void* context,Actor& actor){return select_actor_identity(actor,*static_cast<ActorSelectionContext*>(context));}
std::uint8_t camera(void* context,Actor& actor){return select_actor_camera(actor,*static_cast<ActorSelectionContext*>(context),3);}
std::uint8_t fallback_camera(void* context,Actor& actor){return select_actor_camera(actor,*static_cast<ActorSelectionContext*>(context),16);}
void nearest(void* context,Actor& actor){select_actor_nearest(actor,*static_cast<ActorSelectionContext*>(context));}
Identity& selected_identity(ActorSelectionContext& c){const auto& actor=*c.frame.selection.actor;return identity(c.identities,get<std::uint64_t>(actor,0x40),get<std::uint32_t>(actor,0x28));}
bool normal(ActorSelectionContext& c){
    c.frame.selection.blocked=0;c.actor.force=0;c.state.previous_detail=0;
    auto& node=selected_identity(c);c.state.selected_identity=&node;
    profile_update(c.profile,get<std::uint32_t>(node,0x124),reinterpret_cast<const char16_t*>(reinterpret_cast<const std::uint8_t*>(&node)+0xd0),static_cast<std::uint64_t>(c.frame.time.milliseconds));
    return true;
}
}
void profile_active(PlayerProfile& p,std::uint8_t active){if(!active)p.active=0;else if(!p.active){p.stage=0;p.active=1;}}
void profile_update(PlayerProfile& p,std::uint32_t identifier,const char16_t* text,std::uint64_t now){
    if(p.current!=identifier){p.stable_since=now;p.current=identifier;return;}
    if(now-p.stable_since>5000&&identifier&&p.published!=identifier){
        p.published=identifier;auto* out=p.ascii_name.data();
        for(;;){const auto value=static_cast<std::uint16_t>(*text++);if(value&0xff00)continue;if(!value)break;if(static_cast<std::uint16_t>(value-0x20)<0x5f)*out++=static_cast<char>(value);}
        *out=0;
    }
}
void count_actor(Actor& a,ActorSelectionState& s){
    if(get<std::uint8_t>(a,0x89))++s.counts[2];else if(get<std::uint8_t>(a,0x8a))++s.counts[0];else if(get<std::uint8_t>(a,0x8b))++s.counts[1];
}
std::uint8_t select_actor_address(Actor& a,ActorSelectionContext& c){
    if(get<std::uint8_t>(a,0x89)&&get<std::uint64_t>(a,8)==c.actor.selected_address_value()){choose(a,c,1);return 1;}return 0;
}
std::uint8_t select_actor_identity(Actor& a,ActorSelectionContext& c){
    if(get<std::uint8_t>(a,0x89)){
        const auto& node=identity(c.identities,get<std::uint64_t>(a,0x40),get<std::uint32_t>(a,0x28));
        if(get<std::uint32_t>(node,0x124)==c.actor.me_hash_value()){choose(a,c,2);return 1;}
    }
    return 0;
}
std::uint8_t select_actor_camera(Actor& a,ActorSelectionContext& c,std::uint8_t kind){
    if(get<std::uint8_t>(a,0x89)&&(get<std::uint64_t>(a,8)==c.frame.camera.clock||(!get<std::uint32_t>(a,0x168)&&get<std::uint64_t>(a,0x160)==c.frame.camera.clock))){choose(a,c,kind);return 1;}return 0;
}
void select_actor_nearest(Actor& a,ActorSelectionContext& c){
    if(!get<std::uint8_t>(a,0x89))return;
    float origin[3];std::memcpy(origin,c.camera.position.data(),12);
    const auto y=sub(origin[1],get<float>(a,0x36c)),x=sub(origin[0],get<float>(a,0x368)),z=sub(origin[2],get<float>(a,0x370));
    const auto distance=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(add(add(mul(x,x),mul(y,y)),mul(z,z)))));
    if(c.state.nearest_distance>distance){c.state.nearest_distance=distance;choose(a,c,32);}
}
bool select_actor(ActorSelectionContext& c,const SelectionApi& api){
    c.state.counts.fill(0);business::visit(c.actors,{&c,counts});
    bool lost_detail=false;
    if(c.camera.detail_object)c.state.previous_detail=c.camera.detail_object;
    else if(c.state.previous_detail)lost_detail=true;
    else c.state.previous_detail=0;
    if(c.actor.selected_address_value())business::visit_until(c.actors,{&c,address});
    if(c.frame.selection.actor)return normal(c);
    if(!c.camera.detail_object){
        if(c.actor.me_hash_value()){business::visit_until(c.actors,{&c,identifier});if(c.frame.selection.actor)return normal(c);}
        if(!c.camera.detail_object&&!lost_detail&&c.frame.camera.clock){business::visit_until(c.actors,{&c,camera});if(c.frame.selection.actor)return normal(c);}
    }
    c.frame.selection.blocked=1;c.actor.force=c.frame.camera.clock==c.camera.detail_object;
    profile_update(c.profile,0,nullptr,0);
    if(c.frame.camera.clock&&!c.actor.force)business::visit_until(c.actors,{&c,fallback_camera});
    if(!c.frame.selection.actor){c.actor.force=1;c.state.nearest_distance=std::bit_cast<float>(0x7f7fffffu);business::visit(c.actors,{&c,nearest});}
    if(!c.frame.selection.actor){api.reset_sharing(api.user);return false;}
    c.state.selected_identity=&selected_identity(c);return true;
}
}
