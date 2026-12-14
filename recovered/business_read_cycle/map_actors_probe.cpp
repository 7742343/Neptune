// Verification-only adapter; native original code is never a production dependency.
#include "actor_draw_probe.cpp"
#include "map_actors.hpp"
namespace {
struct MapProbe {
    Context c;Q::MapDrawState map{};std::array<neptune::draw::Point,4> points{};
    std::int32_t kind{};std::uint8_t count{},result{};std::array<Q::MapLandmark,35> landmarks{};
    void schema(){c.schema();
#define F(r,v) c.fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c3f08,map);F(0x2a64b0,c.frame.world.index_a);F(0x2a64b4,c.frame.world.index_b);
#undef F
        c.fields.push_back({P+0x120000,sizeof(points),&points});c.fields.push_back({P+0x120020,sizeof(kind),&kind});
        c.fields.push_back({P+0x120024,1,&count});c.fields.push_back({P+0x120025,1,&result});c.fields.push_back({P+0x120030,sizeof(landmarks),&landmarks});
    }
    void setup(){c.setup();}
};
}
extern "C" __declspec(dllexport) unsigned map_actors_schema(std::uint64_t* out){auto f=std::make_unique<MapProbe>();f->schema();unsigned i=0,offset=0;for(auto& field:f->c.fields){out[i++]=field.address;out[i++]=field.size;out[i++]=offset;offset+=field.size;}return static_cast<unsigned>(f->c.fields.size());}
extern "C" __declspec(dllexport) void map_actors_probe(unsigned mode,std::uint8_t* packet,std::uint8_t* output,void* image,void* first,void* second,void* const* apis,unsigned csr){
    auto storage=std::make_unique<MapProbe>();auto& f=*storage;auto& c=f.c;f.schema();std::size_t offset=0;for(auto& field:c.fields){std::memcpy(field.data,packet+offset,field.size);offset+=field.size;}f.setup();c.draw.fill(0xa5);
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.draw.size(),nullptr};writer.advance=&writer.cursor;unsigned route=0;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& field:c.fields)if(field.address>=B&&field.address<B+0x1000000)std::memcpy(base+field.address-B,field.data,field.size);
        const auto write=[&](unsigned r,const void* source,std::size_t n){std::memcpy(base+r,source,n);};
        write(0x2e7f80,&writer.cursor,8);write(0x2e7f88,&writer.end,8);auto* cursor=base+0x2e7f80;write(0x2e7f90,&cursor,8);base[0x2e8200]=0;
        if(mode<4){
            if(mode<2)reinterpret_cast<void(*)(Q::Actor*)>(base+(mode?0x33264:0x33154))(&c.actor);
            else reinterpret_cast<void(*)(void*,Q::Actor*)>(base+(mode==2?0x3833c:0x388a4))(nullptr,&c.actor);
        }else if(mode==4)f.result=reinterpret_cast<bool(*)(neptune::draw::Point*,neptune::draw::Point*,const neptune::draw::Point*,const neptune::draw::Point*)>(base+0x2ea8)(&f.points[0],&f.points[1],&f.points[2],&f.points[3]);
        else if(mode==5)f.result=reinterpret_cast<bool(*)(const neptune::draw::Point*,const neptune::draw::Point*,const neptune::draw::Point*)>(base+0x74a18)(&f.points[0],&f.points[2],&f.points[3]);
        else {const auto* data=reinterpret_cast<const Q::MapLandmark*(*)(std::int32_t,std::uint8_t*)>(base+0x53ee4)(f.kind,&f.count);f.result=data!=nullptr;if(data)std::memcpy(f.landmarks.data(),data,f.count*sizeof(Q::MapLandmark));}
        for(auto& field:c.fields)if(field.address>=B&&field.address<B+0x1000000)std::memcpy(field.data,base+field.address-B,field.size);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        const neptune::object_catalog::Remote remote{0,0,remote_read,fail};const neptune::object_catalog::Memory memory{nullptr,allocate,reallocate};
        Q::ItemDrawContext common{c.frame,c.tasks.selected,c.references,c.spatial,c.clusters,c.catalog,remote,memory,c.options,c.projection,c.camera,c.metrics,c.selected,c.display,c.hotkeys,c.bones,c.items,writer};
        c.scenes.scenes={first,second};G::OcclusionApi engine{reinterpret_cast<G::Occluded>(apis[0]),reinterpret_cast<G::OccludedPacket>(apis[1]),reinterpret_cast<G::OccludedPacket>(apis[2]),reinterpret_cast<G::OccludedPacket>(apis[3])};
        G::OcclusionContext geometry{c.publication,c.tasks.world.valid,c.scenes,engine};Q::ActorVisibilityContext visibility{c.projection,c.derived,c.camera,c.metrics,c.view.origin,geometry};
        neptune::web_radar_producer::Context radar{c.radar_state,c.radar,c.actor_table,c.frame,c.tasks,c.object_tasks,c.identities,c.tracked,c.options,c.actors.selected_identity,c.bounds,c.sharing,c.peers};
        Q::ActorDrawContext drawing{common,visibility,radar,c.actors,c.motion,c.object,c.view,c.state,c.aim,c.fonts,c.blocked,c.ticks,c.divisor,c.center_x,c.center_y};Q::MapActorContext context{drawing,f.map};
        if(mode==0)Q::draw_bounded_dormant_actor(c.actor,context);else if(mode==1)Q::draw_whole_dormant_actor(c.actor,context);
        else if(mode==2)Q::draw_bounded_actor(c.actor,context);else if(mode==3)Q::draw_whole_actor(c.actor,context);
        else if(mode==4)f.result=Q::clip_map_segment(f.points[0],f.points[1],f.points[2],f.points[3]);
        else if(mode==5)f.result=Q::map_contains(f.points[0],f.points[2],f.points[3]);
        else {const auto* data=Q::map_landmarks(f.kind,f.count);f.result=data!=nullptr;if(data)std::memcpy(f.landmarks.data(),data,f.count*sizeof(Q::MapLandmark));}
    }
    route=_mm_getcsr();_mm_setcsr(old);const auto size=static_cast<std::uint32_t>(writer.cursor-c.draw.data());std::memcpy(output,&size,4);std::memcpy(output+4,&route,4);std::memcpy(output+8,c.draw.data(),c.draw.size());
    c.normalize();offset=0;for(auto& field:c.fields){std::memcpy(packet+offset,field.data,field.size);offset+=field.size;}
}
