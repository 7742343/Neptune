#include "post_primary.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
using Vector=std::array<float,3>;
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float integer(std::uint32_t x){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),std::bit_cast<std::int32_t>(x)));}
float absolute(float x){return f(std::bit_cast<std::uint32_t>(x)&0x7fffffffu);}
std::int32_t truncate(float x){return _mm_cvttss_si32(_mm_set_ss(x));}
template<class T>T load(const void* p,std::size_t offset){T out;std::memcpy(&out,static_cast<const std::uint8_t*>(p)+offset,sizeof(out));return out;}
template<class T>T shared(const position_sharing::State& s,std::uint32_t rva){return load<T>(&s,rva-0x296840);}
Vector relative(const float* point,const frame_reads::World& w){return {sub(point[0],integer(w.index_a)),sub(point[1],integer(w.index_b)),point[2]};}
float distance(const Vector& a,const Vector& b){const auto x=sub(a[0],b[0]),y=sub(a[1],b[1]);return root(add(mul(x,x),mul(y,y)));}
bool active(position_sharing::State& s){return InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(s.reserved_0000.data()),0,0)!=0;}
void visit_peer(void* user,Actor& actor){record_peer_key(actor,*static_cast<PostPrimaryContext*>(user));}
const std::uint8_t* peer_identity(const object_task_reset::State& ids,std::uint32_t key){
    if(!key||!ids.second)return nullptr;
    for(auto* n=ids.second+(key&255u);n;n=n->next)if(n->key==key)return reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(n->value));
    return nullptr;
}
void collect_peers(PostPrimaryContext& c){
    auto& s=c.state;auto& sharing=c.sharing;
    if(active(sharing)){if(!++s.generation)s.generation=1;s.key_count=0;business::visit(c.actors,{&c,visit_peer});}
    c.peers.count=0;if(!active(sharing))return;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&sharing.ui_reader_gate),1);
    s.buffer=std::bit_cast<std::int32_t>(sharing.ui_buffer_selector);
    const auto list=static_cast<std::int64_t>(s.buffer)*110;
    for(std::int32_t i=0;i<shared<std::int32_t>(sharing,0x29f854+static_cast<std::uint32_t>(s.buffer)*4);++i){
        const auto index=shared<std::uint8_t>(sharing,0x29f778+static_cast<std::uint32_t>(list+i));
        if(!shared<std::uint8_t>(sharing,0x29beea+std::uint32_t(index)*16))continue;
        const auto x=shared<float>(sharing,0x29bedc+std::uint32_t(index)*16),y=shared<float>(sharing,0x29bee0+std::uint32_t(index)*16),z=shared<float>(sharing,0x29bee4+std::uint32_t(index)*16);
        if(z>150000.f||!(absolute(x)<1e9f&&absolute(y)<1e9f&&absolute(z)<1e9f))continue;
        const auto offset=static_cast<std::uint32_t>(list+index)*44;
        const auto key=shared<std::uint32_t>(sharing,0x299910+offset);
        auto slot=key&1023u;while(s.keys[slot].generation==s.generation&&s.keys[slot].key!=key)slot=(slot+1)&1023u;
        if(s.keys[slot].generation==s.generation)continue;
        if(shared<std::uint8_t>(sharing,0x299914+offset)==c.selected_identity)continue;
        if(const auto* id=peer_identity(c.identities,key);id&&id[12]&&id[0x21])continue;
        if(!c.frame.selection.blocked&&!c.diagnostic){
            const auto flags=shared<std::uint8_t>(sharing,0x299915+offset);
            if(flags&1){const bool own=(flags&2)&&sharing.config.effective_share_self,team=(flags&12)==12&&sharing.config.effective_share_teammates;if(!own&&!team)continue;}
            else if((flags&4)&&(!(flags&8)||!sharing.config.effective_share_teammates))continue;
        }
        if(c.peers.count>=110)break;
        auto& out=c.peers.points[c.peers.count++];out.index=index;out.x=x;out.y=y;out.z=z;
    }
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&sharing.ui_reader_gate),0);
}
void draw_markers(PostPrimaryContext& c){
    const auto scale=div(c.metrics.height,1440.f);
    constexpr std::array<std::uint32_t,8> icons{static_cast<std::uint32_t>(-1850252208),static_cast<std::uint32_t>(-1555752287),static_cast<std::uint32_t>(-1261252366),static_cast<std::uint32_t>(-966752445),167690087,static_cast<std::uint32_t>(-2124120206),static_cast<std::uint32_t>(-120963203),1882193800};
    for(unsigned i=0;i<4;++i){
        const auto* source=c.frame.chains.result.data()+i*12;if(!load<std::uint64_t>(source,0)&&!load<std::uint32_t>(source,8))continue;
        const auto point=load<Vector>(source,0);const auto p=relative(point.data(),c.frame.world);if(!project_unbounded(p.data(),c.bones.projected,c.camera,c.projection,c.metrics))continue;
        const auto size=mul(mul(scale,12.f),2.55f);
        draw::op0e(c.writer,icons[i+(scale>1.f?4:0)],{sub(c.bones.projected.x,0.f),sub(c.bones.projected.y,mul(size,.5f))},{0.f,size},{f(0x7f7fffffu),size},0xffe5f2f1,0,0.f);
        const std::uint64_t argument=static_cast<std::uint32_t>(truncate(add(div(distance(c.selected.position,p),100.f),.5f)));
        draw::formatted_text(c.writer,{add(c.bones.projected.x,0.f),add(mul(scale,4.f),c.bones.projected.y)},0xffe5f2f1,0xff222222,0,mul(mul(scale,12.f),.9f),0x1200,u"%dM",&argument);
    }
}
}
bool project_unbounded(const float* point,draw::Point& out,const frame_results::Outputs& camera,const ProjectionState& projection,const render_metrics::State& metrics){
    float local[3],transformed[3];Vector camera_position;std::memcpy(camera_position.data(),camera.position.data(),12);for(unsigned i=0;i<3;++i)local[i]=sub(point[i],camera_position[i]);matrix_point(transformed,local,projection.matrix.data());
    if(!(transformed[2]>=f(0x33d6bf95u))){out={0,0};return false;}
    const auto y=sub(metrics.half_height,div(mul(transformed[1],projection.y_scale),transformed[2])),x=add(div(mul(transformed[0],projection.x_scale),transformed[2]),metrics.half_width);
    out.y=y;out.x=x;return true;
}
void record_peer_key(Actor& actor,PostPrimaryContext& c){
    if(!business::field<std::uint8_t>(actor,0x89))return;
    const auto& id=identity(c.identities,business::field<std::uint64_t>(actor,0x40),business::field<std::uint32_t>(actor,0x28));
    const bool alternate=load<std::uint16_t>(&id,0x4c)&&!(load<std::uint8_t>(&id,0x44)&4);const auto key=load<std::uint32_t>(&id,alternate?0x124:0xb4);auto& s=c.state;
    if(!key||s.key_count>=1023)return;
    auto slot=key&1023u;while(s.keys[slot].generation==s.generation&&s.keys[slot].key!=0)slot=(slot+1)&1023u;
    // Original 32E6C compares with EBX=0, not with the incoming key.
    s.key_count=std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(s.key_count)+1);s.keys[slot]={key,s.generation};
}
void select_marker(const float* source,PostPrimaryContext& c){
    if(!load<std::uint64_t>(source,0)&&!load<std::uint32_t>(source,8))return;
    const auto p=relative(source,c.frame.world);if(!(distance(c.selected.position,p)>5000.f))return;
    if(!project_unbounded(p.data(),c.bones.projected,c.camera,c.projection,c.metrics))return;
    const auto error=absolute(sub(c.bones.projected.x,c.metrics.half_width));auto& out=c.state.marker;
    if(!(mul(c.metrics.half_width,.15f)>error&&out.horizontal_error>error))return;
    out.position=p;out.horizontal_error=error;out.valid=1;
}
VehicleCandidate post_primary(PostPrimaryContext& c){
    VehicleCandidate vehicle{nullptr,f(0x7f7fffffu)};
    if(!c.frame.entity.immediate&&c.frame.selection.scheduled){
        for(std::int32_t i=0;i<c.frame.primary_count;++i){auto& node=*c.frame.primary[i];const auto kind=frame_reads::load<std::uint8_t>(node,0x14);if(kind!=33&&(static_cast<std::uint8_t>(kind-32)&0xfd))continue;
            const auto source=frame_reads::load<Vector>(node,0x28),p=relative(source.data(),c.frame.world);if(5000.f>distance(c.selected.position,p))continue;
            if(!project_unbounded(p.data(),c.bones.projected,c.camera,c.projection,c.metrics))continue;
            const auto error=absolute(sub(c.bones.projected.x,c.metrics.half_width));if(vehicle.horizontal_error>error&&mul(c.metrics.half_width,.15f)>error){vehicle.horizontal_error=error;vehicle.node=&node;}
        }
    }
    collect_peers(c);auto& peer=c.state.peer;peer.horizontal_error=f(0x7f7fffffu);peer.valid=0;
    if(!c.frame.entity.immediate&&c.frame.selection.scheduled)for(std::int32_t i=0;i<c.peers.count;++i){const auto& input=c.peers.points[i];const float source[]{input.x,input.y,input.z};const auto p=relative(source,c.frame.world);
        if(5000.f>distance(c.selected.position,p)||!project_unbounded(p.data(),c.bones.projected,c.camera,c.projection,c.metrics))continue;
        const auto error=absolute(sub(c.bones.projected.x,c.metrics.half_width));if(peer.horizontal_error>error&&mul(c.metrics.half_width,.15f)>error){peer.position=p;peer.horizontal_error=error;peer.index=input.index;peer.valid=1;}
    }
    c.state.marker.valid=0;c.state.marker.horizontal_error=f(0x7f7fffffu);
    if(!c.frame.entity.immediate&&c.frame.selection.scheduled){for(unsigned i=0;i<4;++i){const auto point=load<Vector>(c.frame.chains.result.data(),i*12);select_marker(point.data(),c);}draw_markers(c);}
    return vehicle;
}
}
