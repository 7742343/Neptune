#include "retained_target.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
std::int16_t option(const config::Storage& o,std::uint32_t r){std::int16_t v;std::memcpy(&v,o.values.data()+r-0x2a60e0,2);return v;}
float integer(std::uint32_t v){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),std::bit_cast<std::int32_t>(v)));}
float subtract(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
void clear(RetainedTargetState& s){s.kind=-1;s.actor=nullptr;s.vehicle=nullptr;s.peer_position={0,0,0};s.peer_index=0;}
}
RetainedTargetDecision prepare_retained_target(RetainedTargetContext& c){
    auto& s=c.state;
    RetainedTargetDecision out{RetainedTargetRoute::after_selection,0,0,0,0,0,0};
    if(c.camera.detail_enabled||c.menu_visible){
        if(c.frame.chains.blocked)clear(s);
        s.previous_q=0;s.previous_e=0;return out;
    }
    if(!c.frame.selection.scheduled||c.frame.chains.blocked){
        clear(s);s.previous_q=0;s.previous_e=0;return out;
    }
    const auto pressed=[&](std::uint32_t r){return ui::interaction::combined_key(c.keys,option(c.options,r));};
    out.primary=pressed(0x2a6198);out.vehicle=pressed(0x2a619c);out.marker=pressed(0x2a619e);
    out.any=out.primary||out.vehicle||out.marker;
    if(s.kind>=0&&out.any){
        const auto q=ui::interaction::combined_key(c.keys,0x51);
        const auto e=ui::interaction::combined_key(c.keys,0x45);
        out.q_edge=!s.previous_q&&q;out.e_edge=!s.previous_e&&e;
        s.previous_q=q;s.previous_e=e;
    }else{s.previous_q=0;s.previous_e=0;}
    if(s.kind>=0){
        const auto held=(s.kind==0||s.kind==2)?out.primary:s.kind==1?out.vehicle:s.kind==3?out.marker:0;
        if(!held){s.kind=-1;s.actor=nullptr;s.vehicle=nullptr;}
    }
    if(s.kind>=0){
        switch(s.kind){
        case 0:
            if(!s.actor||!business::field<std::uint8_t>(*s.actor,0x89)){s.actor=nullptr;s.kind=-1;}
            break;
        case 1:
            if(!s.vehicle||!frame_reads::load<std::uint8_t>(*s.vehicle,0x15)){s.vehicle=nullptr;s.kind=-1;}
            break;
        case 2:{
            const auto active=InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(c.sharing.reserved_0000.data()),0,0);
            bool found=false;
            if(active)for(std::int32_t i=0;i<c.peers.count;++i){
                const auto& p=c.peers.points[static_cast<std::size_t>(i)];
                if(p.index!=s.peer_index)continue;
                const auto y=subtract(p.y,integer(c.frame.world.index_b));
                const auto x=subtract(p.x,integer(c.frame.world.index_a));
                s.peer_position={x,y,p.z};found=true;break;
            }
            if(!found)s.kind=-1;
            break;
        }
        case 3:if(!c.post.marker.valid)s.kind=-1;break;
        }
    }
    if(s.kind<0&&!c.aim.target&&!c.vehicle.node&&!c.post.peer.valid&&!c.post.marker.valid)
        return {RetainedTargetRoute::after_selection,0,0,0,0,0,0};
    out.route=RetainedTargetRoute::select_position;return out;
}
RetainedTargetPosition select_retained_position(RetainedTargetContext& c,
    const RetainedTargetDecision& keys,float limit,const ActorDrawState& actors){
    auto& s=c.state;RetainedTargetPosition out;
    const auto greater=[](float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b));};
    const auto actor_point=[](const Actor* a){std::array<float,3> p;std::memcpy(p.data(),reinterpret_cast<const std::uint8_t*>(a)+0x368,12);return p;};
    const auto vehicle_point=[&](const frame_reads::Primary* v){
        // The preview is evaluated even when the held-key selection replaces
        // it later in this slice. Keep those original FP side effects.
        const volatile float y=subtract(frame_reads::load<float>(*v,0x2c),integer(c.frame.world.index_b));
        const volatile float z=_mm_cvtss_f32(_mm_add_ss(_mm_set_ss(frame_reads::load<float>(*v,0x30)),_mm_set_ss(220.f)));
        const volatile float x=subtract(frame_reads::load<float>(*v,0x28),integer(c.frame.world.index_a));
        return std::array<float,3>{x,y,z};
    };
    if(s.kind>=0){
        out.preview_kind=s.kind;
        switch(s.kind){
        case 0:out.point=actor_point(s.actor);break;
        case 1:out.point=vehicle_point(s.vehicle);break;
        case 2:out.point=s.peer_position;break;
        case 3:out.point=c.post.marker.position;break;
        }
        return out;
    }
    auto best=limit;
    if(c.post.marker.valid&&greater(best,c.post.marker.horizontal_error)){
        best=c.post.marker.horizontal_error;out={c.post.marker.position,3};
    }
    if(c.vehicle.node&&greater(best,c.vehicle.horizontal_error)){
        best=c.vehicle.horizontal_error;out={vehicle_point(c.vehicle.node),1};
    }
    if(c.aim.target&&greater(best,actors.score)){
        best=actors.score;out={actor_point(c.aim.target),0};
    }
    if(c.post.peer.valid&&greater(best,c.post.peer.horizontal_error))out={c.post.peer.position,2};
    if(!keys.any)return out;
    RetainedTargetPosition chosen;best=limit;
    if(keys.primary){
        if(c.aim.target&&greater(best,actors.score)){best=actors.score;chosen={actor_point(c.aim.target),0};}
        if(c.post.peer.valid&&greater(best,c.post.peer.horizontal_error)){best=c.post.peer.horizontal_error;chosen={c.post.peer.position,2};}
    }
    if(keys.vehicle&&c.vehicle.node&&greater(best,c.vehicle.horizontal_error)){
        best=c.vehicle.horizontal_error;chosen={vehicle_point(c.vehicle.node),1};
    }
    if(keys.marker&&c.post.marker.valid&&greater(best,c.post.marker.horizontal_error))chosen={c.post.marker.position,3};
    if(chosen.preview_kind<0)return out;
    s.kind=chosen.preview_kind;
    switch(s.kind){
    case 0:s.actor=c.aim.target;break;
    case 1:s.vehicle=c.vehicle.node;break;
    case 2:s.peer_index=c.post.peer.index;s.peer_position=c.post.peer.position;break;
    case 3:s.peer_position=c.post.marker.position;break;
    }
    return chosen;
}
}
