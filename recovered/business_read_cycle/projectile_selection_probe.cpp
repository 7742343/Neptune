#include "projectile_selection.hpp"
#include <memory>
#include <vector>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
 neptune::frame_reads::State frame{};neptune::read_tasks::SelectedTask task{};neptune::reference_tasks::State references{};
 neptune::spatial_tasks::State spatial{};neptune::cluster_tasks::State clusters{};neptune::object_catalog::State catalog{};
 neptune::config::Storage options{};Q::ProjectionState projection{};neptune::frame_results::Outputs camera{};
 neptune::render_metrics::State metrics{};Q::SelectedProjectionState selected{};Q::DisplayParameters display{};
 Q::BusinessHotkeyState hotkeys{};Q::BoneState bones{};Q::ItemDrawState state{};Q::ObjectState object{};Q::ObjectViewState view{};
 Q::geometry::Publication publication{};std::uint8_t valid{};float center_x{},center_y{};
 std::array<neptune::frame_reads::Primary,16> nodes{};std::array<neptune::frame_reads::Primary*,16> primary{};
 Q::ProjectileCandidate candidate{};std::vector<Field> fields;
 void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
  F(0x2a60e0,options.values);F(0x2a64f8,frame.entity.immediate);F(0x2a66c0,frame.controls.ready_a);F(0x2a6559,object.previous_config);
  F(0x2a6e68,frame.primary_count);F(0x2a6e98,frame.primary);F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);
  F(0x2876e0,camera.position);F(0x2876ec,projection.x_scale);F(0x2876fc,projection.y_scale);F(0x287700,projection.matrix);F(0x2e8e68,metrics);
  F(0x2a7aa8,selected.position);F(0x2a7b50,display.radius);F(0x2a7628,bones.projected);F(0x2a763c,state.distance);
  F(0x287770,view.origin);F(0x2876a0,center_x);F(0x2876a4,center_y);
  F(0x2a49c0,publication.enabled);F(0x2a49c1,valid);F(0x2a49c2,publication.ready);F(0x2a49e0,publication.origin);
#undef F
  fields.push_back({P,sizeof(nodes),&nodes});fields.push_back({P+0x2000,sizeof(primary),&primary});
  fields.push_back({P+0x3000,8,&candidate.node});fields.push_back({P+0x3008,4,&candidate.score});
 }
 template<class T>void relocate(T*& p){const auto v=reinterpret_cast<std::uintptr_t>(p);for(auto& f:fields)if(v>=f.address&&v-f.address<f.size){p=reinterpret_cast<T*>(static_cast<std::uint8_t*>(f.data)+v-f.address);break;}}
 void normalize(){for(auto& f:fields)for(unsigned i=0;i+8<=f.size;i+=8){auto* p=static_cast<std::uint8_t*>(f.data)+i;std::uint64_t v;std::memcpy(&v,p,8);for(auto& o:fields){const auto q=reinterpret_cast<std::uintptr_t>(o.data);if(v>=q&&v-q<o.size){v=o.address+v-q;break;}}std::memcpy(p,&v,8);}}
};
}
extern "C" __declspec(dllexport) unsigned projectile_selection_schema(std::uint64_t* out){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(auto& f:c->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) void projectile_selection_probe(std::uint8_t* data,void* first,void* second,void* const* api){
 auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,data+offset,f.size);offset+=f.size;}
 c.relocate(c.frame.primary);for(auto& p:c.primary)c.relocate(p);
 const neptune::object_catalog::Remote remote{};const neptune::object_catalog::Memory memory{};neptune::draw::Writer writer{};
 Q::ItemDrawContext common{c.frame,c.task,c.references,c.spatial,c.clusters,c.catalog,remote,memory,c.options,c.projection,c.camera,c.metrics,c.selected,c.display,c.hotkeys,c.bones,c.state,writer};
 Q::geometry::ScenePair scenes{};scenes.scenes={first,second};Q::geometry::OcclusionApi functions{reinterpret_cast<Q::geometry::Occluded>(api[0]),reinterpret_cast<Q::geometry::OccludedPacket>(api[1]),reinterpret_cast<Q::geometry::OccludedPacket>(api[2]),reinterpret_cast<Q::geometry::OccludedPacket>(api[3])};
 Q::geometry::OcclusionContext geometry{c.publication,c.valid,scenes,functions};Q::ProjectileSelectionContext context{common,c.object,c.view,c.center_x,c.center_y,geometry};c.candidate=Q::select_projectile(context);
 c.normalize();offset=0;for(auto& f:c.fields){std::memcpy(data+offset,f.data,f.size);offset+=f.size;}
}
