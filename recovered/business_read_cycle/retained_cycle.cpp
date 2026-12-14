#include "retained_cycle.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float x){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(x)));}
float integer(std::uint32_t i){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),std::bit_cast<std::int32_t>(i)));}
bool greater(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b));}
bool at_least(float a,float b){return _mm_comige_ss(_mm_set_ss(a),_mm_set_ss(b));}
float distance(const std::array<float,3>& a,const std::array<float,3>& b){const auto y=sub(a[1],b[1]),x=sub(a[0],b[0]);return root(add(mul(x,x),mul(y,y)));}
bool projection(const std::array<float,3>& p,draw::Point& out,float fraction,RetainedCycleContext& c){
    if(!project_unbounded(p.data(),out,c.shared.camera,c.projection,c.metrics))return false;
    const auto difference=sub(out.x,c.metrics.half_width);
    const auto absolute=std::bit_cast<float>(std::bit_cast<std::uint32_t>(difference)&0x7fffffffu);
    return !at_least(absolute,mul(c.metrics.half_width,fraction));
}
std::array<float,3> local_position(float x,float y,float z,const frame_reads::World& world){
    const auto ly=sub(y,integer(world.index_b)),lx=sub(x,integer(world.index_a));return {lx,ly,z};
}
template<class T>T link(const RetainedCycleEntry& e){T out;static_assert(sizeof(T)<=8);std::memcpy(&out,e.link.data(),sizeof(T));return out;}
template<class T>void link(RetainedCycleEntry& e,T v){static_assert(sizeof(T)<=8);std::memcpy(e.link.data(),&v,sizeof(T));}
std::array<float,3> actor_position(const Actor& a){std::array<float,3> p;std::memcpy(p.data(),reinterpret_cast<const std::uint8_t*>(&a)+0x368,12);return p;}
}
void collect_retained_actor(Actor& actor,RetainedCycleContext& c){
    if(!business::field<std::uint8_t>(actor,0x89)||business::field<std::uint8_t>(actor,0x255))return;
    const auto p=actor_position(actor);if(greater(5000.f,distance(c.selected.position,p)))return;
    draw::Point out;if(!projection(p,out,std::bit_cast<float>(0x3e19999au),c))return;
    if(c.state.count>=128)return;
    auto& entry=c.state.entries[static_cast<std::size_t>(c.state.count++)];
    entry.kind=0;entry.screen_x=out.x;link(entry,&actor);entry.position=p;
}
void cycle_retained_target(RetainedCycleContext& c,const RetainedTargetDecision& keys,
    RetainedTargetPosition& result,float minimum_distance,float screen_fraction){
    auto& retained=c.shared.state;auto& list=c.state;
    if(retained.kind<0||(!keys.q_edge&&!keys.e_edge))return;
    list.count=0;
    if(keys.primary){
        business::visit(c.actors,{&c,[](void* user,Actor& a){collect_retained_actor(a,*static_cast<RetainedCycleContext*>(user));}});
        for(std::int32_t i=0;i<c.shared.peers.count;++i){
            const auto& peer=c.shared.peers.points[static_cast<std::size_t>(i)];
            const auto p=local_position(peer.x,peer.y,peer.z,c.shared.frame.world);
            if(greater(minimum_distance,distance(c.selected.position,p)))continue;
            draw::Point out;if(!projection(p,out,screen_fraction,c)||list.count>=128)continue;
            auto& entry=list.entries[static_cast<std::size_t>(list.count++)];entry.kind=2;entry.screen_x=out.x;
            entry.position=p;entry.link[0]=peer.index;
        }
    }
    if(keys.vehicle)for(std::int32_t i=0;i<c.shared.frame.primary_count;++i){
        auto* vehicle=c.shared.frame.primary[i];const auto kind=frame_reads::load<std::uint8_t>(*vehicle,0x14);
        if(kind!=0x20&&kind!=0x21&&kind!=0x22)continue;
        const auto p=local_position(frame_reads::load<float>(*vehicle,0x28),frame_reads::load<float>(*vehicle,0x2c),frame_reads::load<float>(*vehicle,0x30),c.shared.frame.world);
        if(greater(minimum_distance,distance(c.selected.position,p)))continue;
        draw::Point out;if(!projection(p,out,screen_fraction,c)||list.count>=128)continue;
        auto& entry=list.entries[static_cast<std::size_t>(list.count++)];entry.kind=1;entry.screen_x=out.x;
        link(entry,vehicle);entry.position=p;entry.position[2]=add(entry.position[2],220.f);
    }
    if(keys.marker&&c.shared.post.marker.valid){
        draw::Point out;
        if(project_unbounded(c.shared.post.marker.position.data(),out,c.shared.camera,c.projection,c.metrics)&&list.count<128){
            auto& entry=list.entries[static_cast<std::size_t>(list.count++)];entry.kind=3;entry.screen_x=out.x;entry.position=c.shared.post.marker.position;
        }
    }
    if(list.count<=1)return;
    for(std::int32_t i=1;i<list.count;++i){
        const auto item=list.entries[static_cast<std::size_t>(i)];auto j=i-1;
        for(;j>=0&&greater(list.entries[static_cast<std::size_t>(j)].screen_x,item.screen_x);--j)
            list.entries[static_cast<std::size_t>(j+1)]=list.entries[static_cast<std::size_t>(j)];
        list.entries[static_cast<std::size_t>(j+1)]=item;
    }
    std::int32_t current=-1;
    for(std::int32_t i=0;i<list.count;++i){const auto& entry=list.entries[static_cast<std::size_t>(i)];
        if(entry.kind!=retained.kind)continue;
        if((retained.kind==0&&link<Actor*>(entry)==retained.actor)||
           (retained.kind==1&&link<frame_reads::Primary*>(entry)==retained.vehicle)||
           (retained.kind==2&&entry.link[0]==retained.peer_index)||retained.kind==3){current=i;break;}
    }
    if(current<0)return;
    auto next=current;
    if(keys.q_edge&&current>0)next=current-1;
    else if(keys.e_edge&&current<list.count-1)next=current+1;
    if(next==current)return;
    const auto& entry=list.entries[static_cast<std::size_t>(next)];retained.kind=entry.kind;result.preview_kind=entry.kind;
    retained.actor=nullptr;retained.vehicle=nullptr;
    switch(entry.kind){
    case 0:retained.actor=link<Actor*>(entry);result.point=actor_position(*retained.actor);break;
    case 1:retained.vehicle=link<frame_reads::Primary*>(entry);result.point=entry.position;break;
    case 2:retained.peer_index=entry.link[0];[[fallthrough]];
    case 3:retained.peer_position=entry.position;result.point=entry.position;break;
    }
}
}
