#include "primary_draw.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;bool output;};
struct Context{
 neptune::frame_reads::State frame{};neptune::read_tasks::SelectedTask task{};neptune::reference_tasks::State references{};
 neptune::spatial_tasks::State spatial{};neptune::cluster_tasks::State clusters{};neptune::object_catalog::State catalog{};
 neptune::config::Storage options{};Q::ProjectionState projection{};neptune::frame_results::Outputs camera{};
 neptune::render_metrics::State metrics{};Q::SelectedProjectionState selected{};Q::DisplayParameters display{};
 Q::BusinessHotkeyState hotkeys{};Q::BoneState bones{};Q::ItemDrawState state{};Q::TrajectoryState trajectories{};
 neptune::read_task_tables::Primary primary{};Q::geometry::Publication publication{};std::uint8_t valid{},vehicles{};
 std::array<neptune::frame_reads::Primary,72> primary_nodes{};std::array<neptune::frame_reads::Primary*,8> primary_all{};
 std::array<neptune::object_names::Entry,1040> catalog_nodes{};std::array<char16_t,2048> strings{};
 std::array<std::uint8_t,0x40000> draw{};std::vector<Field> fields;
 void schema(){
#define F(r,v,o) fields.push_back({B+(r),sizeof(v),&(v),o})
  F(0x2a60e0,options.values,false);F(0x2a7538,catalog.cache.buckets,false);F(0x28eff4,catalog.language,false);
  F(0x2876c0,frame.time.frame_interval,false);F(0x2876c8,frame.cache.generation,false);F(0x28774c,frame.world.fallback_count,false);
  F(0x2a6e70,primary.buckets,false);F(0x2a6e68,frame.primary_count,false);F(0x2a6e98,frame.primary,false);
  F(0x2a64b0,frame.world.index_a,false);F(0x2a64b4,frame.world.index_b,false);F(0x2876e0,camera.position,false);F(0x2876ec,projection.x_scale,false);F(0x2876fc,projection.y_scale,false);F(0x287700,projection.matrix,false);
  F(0x2e8e68,metrics,false);F(0x2a7aa8,selected.position,false);F(0x2a7b58,display.colors,false);F(0x2a75a4,hotkeys.battle_mode,false);F(0x2a64f8,frame.entity.immediate,false);F(0x20ad59,vehicles,false);
  F(0x2a7628,bones.projected,true);F(0x2a763c,state.distance,true);F(0x2a7640,state.count,true);F(0x2a7b80,trajectories.entries,true);F(0x2c1700,trajectories.snapshot,true);F(0x2c1704,trajectories.counter,true);
  F(0x2a49c0,publication.enabled,false);F(0x2a49c1,valid,false);F(0x2a49c2,publication.ready,false);F(0x2a49e0,publication.origin,false);
#undef F
#define A(r,v) fields.push_back({P+(r),sizeof(v),&(v),false})
  A(0,primary_nodes);A(0x7000,primary_all);A(0x10000,catalog_nodes);A(0x20000,strings);
#undef A
 }
 template<class T>void relocate(T*& value){const auto address=reinterpret_cast<std::uintptr_t>(value);if(!address)return;for(auto& f:fields)if(f.address<=address&&address<f.address+f.size){value=reinterpret_cast<T*>(static_cast<std::uint8_t*>(f.data)+address-f.address);return;}}
 void relocate_all(){
  relocate(primary.buckets);relocate(frame.primary);relocate(catalog.cache.buckets);
  for(auto& p:primary_all)relocate(p);
  for(auto& n:primary_nodes){auto* p=neptune::frame_reads::load<void*>(n,0x158);relocate(p);neptune::frame_reads::store(n,0x158,p);}
  for(auto& n:catalog_nodes){relocate(n.name);relocate(n.secondary_name);relocate(n.next);}
  catalog.options=options.values.data()+0x120;
 }
};
void* allocate(void*,std::size_t n){return std::malloc(n);}void* reallocate(void*,void* p,std::size_t n){return std::realloc(p,n);}void fail(std::uint32_t){std::abort();}
std::int32_t remote_read(neptune::memory::Handle,std::uint32_t,std::uint64_t,void*,std::uint32_t,std::uint32_t*,std::uint64_t){std::abort();}
}
extern "C" __declspec(dllexport) unsigned primary_draw_schema(std::uint64_t* out){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(auto& f:c->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;out[i++]=f.output;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) void primary_draw_probe(std::uint8_t* packet,std::uint8_t* output,void* scene0,void* scene1,Q::geometry::Intersect intersect,Q::geometry::GeometryTransform transform){
 auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.relocate_all();c.draw.fill(0xa5);
 neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.draw.size(),nullptr};writer.advance=&writer.cursor;
 const neptune::object_catalog::Remote remote{0,0,remote_read,fail};const neptune::object_catalog::Memory memory{nullptr,allocate,reallocate};
 Q::ItemDrawContext common{c.frame,c.task,c.references,c.spatial,c.clusters,c.catalog,remote,memory,c.options,c.projection,c.camera,c.metrics,c.selected,c.display,c.hotkeys,c.bones,c.state,writer};
 Q::geometry::ScenePair scenes{{scene0,scene1},{}};Q::geometry::HitContext hit{c.publication,c.valid,scenes,intersect,transform};Q::PrimaryDrawContext context{common,c.primary,c.vehicles,c.trajectories,hit};Q::draw_primary(context);
 const auto used=static_cast<std::uint32_t>(writer.cursor-c.draw.data());std::memcpy(output,&used,4);std::memcpy(output+4,c.draw.data(),used);
 offset=0;for(auto& f:c.fields){if(f.output)std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}
}
