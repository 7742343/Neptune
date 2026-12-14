#include "actor_selection.hpp"
#include <cstring>
#include <vector>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;};
struct Context {
    neptune::frame_reads::State frame{};neptune::frame_results::Outputs camera{};Q::ActorState actor{};neptune::business::ActorTable actors{};
    neptune::object_task_reset::State identities{};neptune::identity_task_advance::State identity_state{};Q::ActorSelectionState state{};Q::PlayerProfile profile{};
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x60000);std::vector<Field> fields;
    std::uint32_t mode=0,index=0;std::uint64_t result=0,reset_count=0;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6fd8,actors.buckets);F(0x2a6fe0,frame.selection.actor);F(0x287687,frame.selection.blocked);F(0x28769c,actor.force);F(0x2876d8,frame.camera.clock);F(0x2876b0,frame.time.milliseconds);
        F(0x2876e0,camera.position);F(0x2a64c0,camera.detail_object);F(0x2a6d98,actor.selected_address);F(0x2a5cc4,actor.me_hash);
        F(0x2a5d80,identities.large);F(0x2a5d78,identities.first);F(0x2a5d08,identities.generation);F(0x2a5f30,identities.current);
        F(0x2a5485,identity_state.selected_kind);F(0x2a676c,state.counts);F(0x2a7a98,state.previous_detail);F(0x2a7aa0,state.nearest_distance);F(0x2a70e8,state.selected_identity);
        F(0x2a4908,profile.stable_since);F(0x2a4910,profile.current);F(0x28f10c,profile.published);F(0x28f110,profile.ascii_name);F(0x28f150,profile.active);F(0x28f151,profile.stage);
#undef F
        fields.push_back({P,static_cast<std::uint32_t>(arena.size()),arena.data()});fields.push_back({P+0x60000,4,&mode});fields.push_back({P+0x60004,4,&index});fields.push_back({P+0x60008,8,&result});fields.push_back({P+0x60010,8,&reset_count});
    }
    std::uint64_t local(std::uint64_t v){for(const auto& f:fields)if(v>=f.address&&v-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.data)+v-f.address);return v;}
    std::uint64_t address(std::uint64_t v){for(const auto& f:fields){const auto p=reinterpret_cast<std::uintptr_t>(f.data);if(v>=p&&v-p<f.size)return f.address+v-p;}return v;}
    template<class T>void pointer(T*& p){p=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(p)));}
    void setup(){
        pointer(actors.buckets);pointer(frame.selection.actor);pointer(state.selected_identity);pointer(identities.large);pointer(identities.first);
        for(unsigned i=0;i<144;++i){pointer(identities.large[i].next);pointer(identities.first[i].next);identities.first[i].value=local(identities.first[i].value);}
        for(unsigned i=0;i<80;++i)pointer(actors.buckets[i].next);
    }
    void output(){for(auto& f:fields)for(unsigned i=0;i+8<=f.size;i+=8){auto* p=static_cast<std::uint8_t*>(f.data)+i;std::uint64_t v;std::memcpy(&v,p,8);v=address(v);std::memcpy(p,&v,8);}}
    Q::ActorSelectionContext context(){return {actors,frame,camera,actor,identities,identity_state,state,profile};}
};
void reset(void* user){++static_cast<Context*>(user)->reset_count;}
}
extern "C" __declspec(dllexport) unsigned actor_selection_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,offset=0;for(const auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) void actor_selection_probe(std::uint8_t* packet){
    Context c;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.setup();auto context=c.context();auto& a=c.actors.buckets[c.index];
    switch(c.mode){
    case 0:c.result=Q::select_actor(context,{&c,reset});break;
    case 1:Q::count_actor(a,c.state);break;
    case 2:c.result=Q::select_actor_address(a,context);break;
    case 3:c.result=Q::select_actor_identity(a,context);break;
    case 4:c.result=Q::select_actor_camera(a,context,3);break;
    case 5:c.result=Q::select_actor_camera(a,context,16);break;
    case 6:Q::select_actor_nearest(a,context);break;
    case 7:Q::profile_active(c.profile,static_cast<std::uint8_t>(c.index));break;
    case 8:Q::profile_update(c.profile,c.actor.me_hash,reinterpret_cast<const char16_t*>(c.arena.data()+0x20000),static_cast<std::uint64_t>(c.frame.time.milliseconds));break;
    }
    c.output();offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}
}
