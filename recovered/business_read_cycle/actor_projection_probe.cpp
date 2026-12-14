#include "actor_projection.hpp"
#include <bit>
#include <cstring>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;};
struct Context {
    Q::Actor actor{};Q::ActorState control{};neptune::frame_results::Outputs camera{};Q::ProjectionState projection{};Q::ProjectionDerived derived{};
    neptune::render_metrics::State metrics{};Q::BoneState bones{};Q::ActorProjectionState state{};std::array<std::uint32_t,8> extra{};std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x28769c,control.force);F(0x2876e0,camera.position);F(0x2876f0,camera.rotation);F(0x2876ec,projection.x_scale);F(0x2876fc,projection.y_scale);F(0x287700,projection.matrix);
        F(0x287740,derived.basis[0]);F(0x287750,derived.basis[1]);F(0x287760,derived.basis[2]);F(0x2e8e70,metrics.half_width);F(0x2e8e74,metrics.half_height);
        F(0x2a7628,bones.projected);F(0x2a6778,state.offscreen);F(0x2a6780,state.behind);
#undef F
        fields.push_back({P,sizeof(actor),&actor});fields.push_back({P+0x10000,sizeof(extra),extra.data()});
    }
};
}
extern "C" __declspec(dllexport) unsigned actor_projection_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,offset=0;for(const auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) void actor_projection_probe(unsigned mode,std::uint8_t* packet,unsigned mxcsr){
    Context c;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    Q::ActorProjectionContext context{c.control,c.camera,c.projection,c.derived,c.metrics,c.bones,c.state};
    float point[3],depth=std::bit_cast<float>(c.extra[5]);neptune::draw::Point out;std::memcpy(point,c.extra.data(),12);std::memcpy(&out,c.extra.data()+3,8);
    if(mode==0)Q::actor_project(c.actor,context);
    else if(mode==1){c.extra[7]=Q::project_point_depth(point,out,depth,c.camera,c.projection,c.metrics);std::memcpy(c.extra.data()+3,&out,8);c.extra[5]=std::bit_cast<std::uint32_t>(depth);}
    else if(mode==2)c.extra[7]=std::bit_cast<std::uint32_t>(Q::point_screen_size(point,std::bit_cast<float>(c.extra[6]),c.camera,c.projection));
    _mm_setcsr(previous);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}
}
