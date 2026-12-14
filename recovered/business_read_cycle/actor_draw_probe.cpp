// Test-only original/native adapter. No image is used by production source.
#include "actor_draw.hpp"
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace G=Q::geometry;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    neptune::frame_reads::State frame{};neptune::read_tasks::State tasks{};neptune::reference_tasks::State references{};
    neptune::spatial_tasks::State spatial{};neptune::cluster_tasks::State clusters{};neptune::object_catalog::State catalog{};
    neptune::config::Storage options{};Q::ProjectionState projection{};Q::ProjectionDerived derived{};neptune::frame_results::Outputs camera{};
    neptune::render_metrics::State metrics{};Q::SelectedProjectionState selected{};Q::DisplayParameters display{};
    Q::BusinessHotkeyState hotkeys{};Q::BoneState bones{};Q::ItemDrawState items{};Q::ActorState actors{};Q::MotionHistory motion{};
    Q::ObjectState object{};Q::ObjectViewState view{};Q::ActorDrawState state{};Q::ActorAimState aim{};neptune::font::FontCache fonts{};
    neptune::web_radar_producer::State radar_state{};neptune::web_radar::State radar{};neptune::business::ActorTable actor_table{};
    neptune::object_task_stages::State object_tasks{};neptune::object_task_stages::Bounds bounds{};neptune::object_task_reset::State identities{};
    neptune::identity_task_advance::State tracked{};neptune::position_sharing::State sharing{};neptune::web_radar_producer::PeerView peers{};
    G::Publication publication{};G::ScenePair scenes{};
    std::uint8_t blocked{};std::int64_t ticks{},divisor{};float center_x{},center_y{},margin{};Q::Actor actor{};
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x100000);std::array<std::uint8_t,0x10000> draw{};std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a60e0,options.values);F(0x2876b0,frame.time.milliseconds);F(0x28769c,actors.force);F(0x287681,blocked);
        F(0x2e7f60,ticks);F(0x28f020,divisor);F(0x2876a0,center_x);F(0x2876a4,center_y);F(0x2a6559,object.previous_config);
        F(0x2a66c0,frame.controls.ready_a);F(0x2a542d,frame.selection.scheduled);F(0x2a6768,view.control_value);
        F(0x2a6fe8,aim.target);F(0x2a75d7,aim.retained);F(0x2a7624,aim.retained_horizontal);
        F(0x2a7aa8,selected.position);F(0x2a7ac4,selected.scalar);F(0x28a9e8,motion.velocity);F(0x2a7b50,display.radius);
        F(0x2876e0,camera.position);F(0x2876ec,projection.x_scale);F(0x2876fc,projection.y_scale);F(0x287700,projection.matrix);
        F(0x287740,derived.basis[0]);F(0x287750,derived.basis[1]);F(0x287770,view.origin);F(0x2a49e0,publication.origin);
        F(0x2a49c0,publication.enabled);F(0x2a49c1,tasks.world.valid);F(0x2a49c2,publication.ready);F(0x2e8e68,metrics);
        F(0x2a763c,items.distance);F(0x2a7628,bones.projected);F(0x2a75c0,hotkeys.last_message);F(0x28eff4,catalog.language);
        F(0x2a7538,catalog.cache.buckets);F(0x2e7f30,fonts.groups);
        F(0x2a5d80,identities.large);F(0x2a5d78,identities.first);F(0x2a5d70,identities.second);F(0x2a5d08,identities.generation);F(0x2a5f30,identities.current);
        F(0x2a70f8,tracked.tracked);F(0x28f0d8,tracked.account_flags);F(0x28f108,tracked.account_generation);
        F(0x2a53b7,tasks.object.pending);F(0x2a5ca4,tasks.object.count);F(0x2a5494,tasks.object.data_valid);F(0x2a5487,tasks.object.aux_ready);F(0x2a7100,tasks.object.reference);F(0x2a54a0,object_tasks.retained);
        F(0x2c3e34,state.score);F(0x2c3e38,state.selected);F(0x2c3e40,state.fallback_score);F(0x2c3e48,state.fallback);F(0x2c3e50,state.prefer_downed);
        F(0x2c3e54,state.text);F(0x2c3e6c,state.colors);F(0x2c3e84,state.nearby_count);F(0x2c3e88,state.nearest);F(0x2c3e90,state.nearest_distance);
#undef F
        fields.push_back({P,sizeof(actor),&actor});fields.push_back({P+0x10000,static_cast<unsigned>(arena.size()),arena.data()});fields.push_back({P+0x110000,4,&margin});
    }
    std::uint64_t local(std::uint64_t value){for(auto& f:fields)if(value>=f.address&&value-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.data)+value-f.address);return value;}
    std::uint64_t address(std::uint64_t value){for(auto& f:fields){const auto start=reinterpret_cast<std::uintptr_t>(f.data);if(value>=start&&value-start<f.size)return f.address+value-start;}return value;}
    template<class T>void relocate(T*& value){value=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(value)));}
    template<class T>void fp(T& node,unsigned off){auto* value=neptune::frame_reads::load<void*>(node,off);relocate(value);neptune::frame_reads::store(node,off,value);}
    void setup(){
        relocate(identities.large);relocate(identities.first);relocate(identities.second);relocate(tracked.tracked);relocate(tracked.account_flags);relocate(catalog.cache.buckets);relocate(fonts.groups);
        relocate(aim.target);relocate(state.selected);relocate(state.fallback);relocate(state.nearest);relocate(hotkeys.last_message);
        for(unsigned i=0;i<128;++i){relocate(identities.large[i].next);relocate(identities.first[i].next);identities.first[i].value=local(identities.first[i].value);}
        for(unsigned i=0;i<256;++i){relocate(identities.second[i].next);identities.second[i].value=local(identities.second[i].value);fp(tracked.tracked[i],0xa8);relocate(tracked.account_flags[i].next);}
        for(unsigned i=0;i<1024;++i){auto& n=catalog.cache.buckets[i];relocate(n.name);relocate(n.secondary_name);relocate(n.next);}
        for(unsigned i=0;i<512;++i)relocate(fonts.groups[i].glyphs);
        catalog.options=options.values.data()+0x120;
    }
    void normalize(){
        const char16_t* labels[]{u"合作者",u"Partner",u"领导者",u"Leader",u"掉线",u"Offline",u"伤害 %d",u"Dam %d"};
        const std::uint32_t rvas[]{0x1746b0,0x1746b8,0x1746c8,0x1746d0,0x1746e0,0x1746e8,0x1746f8,0x174708};
        auto p=reinterpret_cast<std::uintptr_t>(hotkeys.last_message);
        if(p&&(p<B||p>=B+0x1000000))for(unsigned i=0;i<8;++i)if(std::char_traits<char16_t>::compare(hotkeys.last_message,labels[i],std::char_traits<char16_t>::length(labels[i])+1)==0){hotkeys.last_message=reinterpret_cast<const char16_t*>(B+rvas[i]);break;}
        for(auto& f:fields)for(unsigned i=0;i+8<=f.size;i+=8){auto* p=static_cast<std::uint8_t*>(f.data)+i;std::uint64_t value;std::memcpy(&value,p,8);value=address(value);std::memcpy(p,&value,8);}
    }
};
void* allocate(void*,std::size_t n){return std::malloc(n);}void* reallocate(void*,void* p,std::size_t n){return std::realloc(p,n);}void fail(std::uint32_t){std::abort();}
std::int32_t remote_read(neptune::memory::Handle,std::uint32_t,std::uint64_t,void*,std::uint32_t,std::uint32_t*,std::uint64_t){std::abort();}
}
extern "C" __declspec(dllexport) unsigned actor_draw_schema(std::uint64_t* out){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(auto& f:c->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) void actor_draw_probe(unsigned mode,std::uint8_t* packet,std::uint8_t* output,void* image,void* first,void* second,void* const* apis,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.setup();c.draw.fill(0xa5);
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.draw.size(),nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto write=[&](unsigned r,const void* source,std::size_t n){std::memcpy(base+r,source,n);};
        write(0x2e7f80,&writer.cursor,8);write(0x2e7f88,&writer.end,8);auto* cursor=base+0x2e7f80;write(0x2e7f90,&cursor,8);base[0x2e8200]=0;
        if(mode==0)reinterpret_cast<void(*)(void*,Q::Actor*)>(base+0x34d00)(nullptr,&c.actor);
        else if(mode==1)reinterpret_cast<void(*)(Q::Actor*)>(base+0x32eac)(&c.actor);
        else reinterpret_cast<void(*)(const float*,neptune::draw::Point*,float)>(base+0x4348)(reinterpret_cast<const float*>(reinterpret_cast<const std::uint8_t*>(&c.actor)+0x368),reinterpret_cast<neptune::draw::Point*>(base+0x2a7628),c.margin);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        const neptune::object_catalog::Remote remote{0,0,remote_read,fail};const neptune::object_catalog::Memory memory{nullptr,allocate,reallocate};
        Q::ItemDrawContext common{c.frame,c.tasks.selected,c.references,c.spatial,c.clusters,c.catalog,remote,memory,c.options,c.projection,c.camera,c.metrics,c.selected,c.display,c.hotkeys,c.bones,c.items,writer};
        c.scenes.scenes={first,second};G::OcclusionApi engine{reinterpret_cast<G::Occluded>(apis[0]),reinterpret_cast<G::OccludedPacket>(apis[1]),reinterpret_cast<G::OccludedPacket>(apis[2]),reinterpret_cast<G::OccludedPacket>(apis[3])};
        G::OcclusionContext geometry{c.publication,c.tasks.world.valid,c.scenes,engine};Q::ActorVisibilityContext visibility{c.projection,c.derived,c.camera,c.metrics,c.view.origin,geometry};
        neptune::web_radar_producer::Context radar{c.radar_state,c.radar,c.actor_table,c.frame,c.tasks,c.object_tasks,c.identities,c.tracked,c.options,c.actors.selected_identity,c.bounds,c.sharing,c.peers};
        Q::ActorDrawContext context{common,visibility,radar,c.actors,c.motion,c.object,c.view,c.state,c.aim,c.fonts,c.blocked,c.ticks,c.divisor,c.center_x,c.center_y};
        if(mode==0)Q::draw_actor(c.actor,context);else if(mode==1)Q::draw_inactive_actor_damage(c.actor,context);
        else{const auto point=neptune::business::field<std::array<float,3>>(c.actor,0x368);Q::project_clamped(point.data(),c.bones.projected,c.margin,c.camera,c.projection,c.metrics);}
    }
    _mm_setcsr(old);const auto size=static_cast<std::uint32_t>(writer.cursor-c.draw.data());std::memcpy(output,&size,4);std::memcpy(output+4,c.draw.data(),size);
    c.normalize();offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}
}
