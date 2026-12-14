#include "post_primary.hpp"
#include <cstring>
#include <memory>
#include <vector>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
 neptune::frame_reads::State frame{};neptune::frame_results::Outputs camera{};Q::ProjectionState projection{};neptune::render_metrics::State metrics{};Q::SelectedProjectionState selected{};Q::BoneState bones{};
 neptune::business::ActorTable actors{};neptune::object_task_reset::State identities{};neptune::position_sharing::State sharing{};neptune::web_radar_producer::PeerView peers{};Q::PostPrimaryState state{};
 std::uint32_t selected_identity{};std::uint8_t diagnostic{};Q::VehicleCandidate candidate{};
 std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x70000);std::array<std::uint8_t,0x10000> draw{};std::vector<Field> fields;
 void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
  F(0x2a64f8,frame.entity.immediate);F(0x2a542d,frame.selection.scheduled);F(0x287687,frame.selection.blocked);F(0x28eff1,diagnostic);F(0x2a7980,selected_identity);
  F(0x2a6e68,frame.primary_count);F(0x2a6e98,frame.primary);F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);F(0x2a7aa8,selected.position);F(0x2a67a0,frame.chains.result);
  F(0x2876e0,camera.position);F(0x2876ec,projection.x_scale);F(0x2876fc,projection.y_scale);F(0x287700,projection.matrix);F(0x2e8e68,metrics);F(0x2a7628,bones.projected);
  F(0x2a6fd8,actors.buckets);F(0x2a5d80,identities.large);F(0x2a5d78,identities.first);F(0x2a5d70,identities.second);F(0x2a5d08,identities.generation);F(0x2a5f30,identities.current);
  F(0x296840,sharing);F(0x2c1710,peers.points);F(0x2c1df0,peers.count);F(0x2c1df4,state.buffer);F(0x2c1e00,state.keys);F(0x2c3e00,state.generation);F(0x2c3e04,state.key_count);
  F(0x2c3e08,state.peer.position);F(0x2c3e14,state.peer.horizontal_error);F(0x2c3e18,state.peer.index);F(0x2c3e19,state.peer.valid);
  F(0x2c3e20,state.marker.position);F(0x2c3e2c,state.marker.horizontal_error);F(0x2c3e30,state.marker.valid);
#undef F
  fields.push_back({P,static_cast<std::uint32_t>(arena.size()),arena.data()});fields.push_back({P+0x70000,8,&candidate.node});fields.push_back({P+0x70008,4,&candidate.horizontal_error});
 }
 std::uint64_t local(std::uint64_t v){for(auto& f:fields)if(v>=f.address&&v-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.data)+v-f.address);return v;}
 std::uint64_t address(std::uint64_t v){for(auto& f:fields){const auto p=reinterpret_cast<std::uintptr_t>(f.data);if(v>=p&&v-p<f.size)return f.address+v-p;}return v;}
 template<class T>void relocate(T*& p){p=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(p)));}
 void setup(){
  relocate(actors.buckets);relocate(identities.large);relocate(identities.first);relocate(identities.second);relocate(frame.primary);
  for(unsigned i=0;i<144;++i){relocate(identities.large[i].next);relocate(identities.first[i].next);identities.first[i].value=local(identities.first[i].value);}
  for(unsigned i=0;i<272;++i){relocate(identities.second[i].next);identities.second[i].value=local(identities.second[i].value);}
  for(unsigned i=0;i<80;++i)relocate(actors.buckets[i].next);
  for(unsigned i=0;i<8;++i)relocate(frame.primary[i]);
 }
 void normalize(){for(auto& f:fields)for(unsigned i=0;i+8<=f.size;i+=8){auto* p=static_cast<std::uint8_t*>(f.data)+i;std::uint64_t v;std::memcpy(&v,p,8);v=address(v);std::memcpy(p,&v,8);}}
};
}
extern "C" __declspec(dllexport) unsigned post_primary_schema(std::uint64_t* out){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(auto& f:c->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) void post_primary_probe(std::uint8_t* packet,std::uint8_t* output){
 auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t off=0;for(auto& f:c.fields){std::memcpy(f.data,packet+off,f.size);off+=f.size;}c.setup();c.draw.fill(0xa5);
 neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.draw.size(),nullptr};writer.advance=&writer.cursor;
 Q::PostPrimaryContext context{c.frame,c.camera,c.projection,c.metrics,c.selected,c.bones,writer,c.actors,c.identities,c.sharing,c.peers,c.state,c.selected_identity,c.diagnostic};c.candidate=Q::post_primary(context);
 const auto used=static_cast<std::uint32_t>(writer.cursor-c.draw.data());std::memcpy(output,&used,4);std::memcpy(output+4,c.draw.data(),used);
 c.normalize();off=0;for(auto& f:c.fields){std::memcpy(packet+off,f.data,f.size);off+=f.size;}
}
