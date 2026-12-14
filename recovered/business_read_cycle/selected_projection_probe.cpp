#include "selected_projection.hpp"
#include <cstring>
#include <vector>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;};
struct Context {
    std::array<Q::Actor,80> nodes{};neptune::business::ActorTable actors{};neptune::frame_reads::State frame{};Q::ActorState control{};
    neptune::frame_results::Outputs camera{};Q::ProjectionState projection{};Q::ProjectionDerived derived{};neptune::render_metrics::State metrics{};
    Q::BoneState bones{};Q::ActorProjectionState counts{};Q::SelectedProjectionState selected{};std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6fd8,actors.buckets);F(0x2a6fe0,frame.selection.actor);F(0x28774c,frame.world.fallback_count);F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);
        F(0x28769c,control.force);F(0x2876e0,camera.position);F(0x2876f0,camera.rotation);F(0x2876ec,projection.x_scale);F(0x2876fc,projection.y_scale);F(0x287700,projection.matrix);
        F(0x287740,derived.basis[0]);F(0x287750,derived.basis[1]);F(0x287760,derived.basis[2]);F(0x2e8e70,metrics.half_width);F(0x2e8e74,metrics.half_height);
        F(0x2a7628,bones.projected);F(0x2a6778,counts.offscreen);F(0x2a6780,counts.behind);F(0x2a7aa8,selected.position);F(0x2a7ab8,selected.world_position);F(0x2a7ac4,selected.scalar);
#undef F
        fields.push_back({P,sizeof(nodes),nodes.data()});
    }
    template<class T>void pointer(T*& p){const auto v=reinterpret_cast<std::uintptr_t>(p);if(P<=v&&v<P+sizeof(nodes))p=reinterpret_cast<T*>(reinterpret_cast<std::uint8_t*>(nodes.data())+v-P);}
    template<class T>void original(T*& p){const auto v=reinterpret_cast<std::uintptr_t>(p),begin=reinterpret_cast<std::uintptr_t>(nodes.data());if(begin<=v&&v<begin+sizeof(nodes))p=reinterpret_cast<T*>(P+v-begin);}
};
}
extern "C" __declspec(dllexport) unsigned selected_projection_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,offset=0;for(const auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) void selected_projection_probe(std::uint8_t* packet){
    Context c;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    c.pointer(c.actors.buckets);c.pointer(c.frame.selection.actor);for(auto& actor:c.nodes)c.pointer(actor.next);
    Q::ActorProjectionContext context{c.control,c.camera,c.projection,c.derived,c.metrics,c.bones,c.counts};Q::project_selected(c.actors,c.frame,context,c.selected);
    c.original(c.actors.buckets);c.original(c.frame.selection.actor);for(auto& actor:c.nodes)c.original(actor.next);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}
}
