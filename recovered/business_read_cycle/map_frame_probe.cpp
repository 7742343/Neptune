// Verification-only adapter; native original code is never a production dependency.
#include "actor_draw_probe.cpp"
#include "map_frame.hpp"
#include <bit>
#include <cstdio>
namespace {
struct MapFrameProbe {
    Context c;Q::MapDrawState map{};Q::PostPrimaryState post{};neptune::frame_followup::State followup{};neptune::render_options::State render{};
    std::array<Q::Actor,64> buckets{};std::array<std::uint8_t,0x6900> locals{};unsigned route{};
    void schema(){c.schema();
#define F(r,v) c.fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c3f08,map);F(0x296840,c.sharing);F(0x2c1710,c.peers.points);F(0x2c1df0,c.peers.count);F(0x2c1df4,post.buffer);
        F(0x2a64f8,c.frame.entity.immediate);F(0x2a6530,c.frame.entity.disabled);F(0x291b97,c.frame.chains.blocked);F(0x287687,c.frame.selection.blocked);
        F(0x2a6534,c.frame.status.scalar);F(0x2a6538,followup.status_scalar);F(0x2a653c,followup.status_position);F(0x2a6508,followup.entity_data);
        F(0x2e86b8,render.aspect_scale);F(0x2a64b0,c.frame.world.index_a);F(0x2a64b4,c.frame.world.index_b);F(0x2a6fe0,c.frame.selection.actor);
        F(0x2a7540,c.catalog.cache.sentinel);F(0x2a7570,c.catalog.cache.first);F(0x2a6fd8,c.actor_table.buckets);
        F(0x2a6e68,c.frame.primary_count);F(0x2a6f3c,c.frame.secondary_count);F(0x2a6e98,c.frame.primary);F(0x2a6f70,c.frame.secondary);
        F(0x2a7b58,c.display.colors);F(0x2a7ab8,c.selected.world_position);F(0x2a75a4,c.hotkeys.battle_mode);F(0x2a67a0,c.frame.chains.result);
#undef F
        c.fields.push_back({P+0x120000,sizeof(buckets),&buckets});c.fields.push_back({P+0x160000,sizeof(route),&route});
    }
    void setup(){c.setup();c.relocate(c.actor_table.buckets);c.relocate(c.actor.next);for(auto& a:buckets)c.relocate(a.next);
        c.relocate(c.catalog.cache.first);c.relocate(c.catalog.cache.sentinel.name);c.relocate(c.catalog.cache.sentinel.secondary_name);
        c.relocate(c.frame.primary);c.relocate(c.frame.secondary);c.relocate(c.frame.selection.actor);
        for(int i=0;i<c.frame.primary_count;++i){c.relocate(c.frame.primary[i]);} for(int i=0;i<c.frame.secondary_count;++i){c.relocate(c.frame.secondary[i]);}
    }
};
}
extern "C" unsigned map_frame_original_stage(void*,void*);
asm(".text\n.globl map_frame_original_stage\nmap_frame_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nlea 0x2a67a0(%rcx),%r13\nlea 0x5b4ef(%rcx),%r11\ncall map_frame_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "map_frame_stage_enter:\nsub $64,%rsp\nxor %eax,%eax\nxorps %xmm10,%xmm10\nmovss 0x2e8e78(%rcx),%xmm8\nmovss 0x2e8e84(%rcx),%xmm7\nmovss -0x80(%rbp),%xmm14\nmovss -0x58(%rbp),%xmm13\nmovss 0x6698(%rbp),%xmm15\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned map_frame_schema(std::uint64_t* out){auto f=std::make_unique<MapFrameProbe>();f->schema();unsigned i=0,offset=0;for(auto& field:f->c.fields){out[i++]=field.address;out[i++]=field.size;out[i++]=offset;offset+=field.size;}return static_cast<unsigned>(f->c.fields.size());}
extern "C" __declspec(dllexport) void map_frame_probe(unsigned mode,std::uint8_t* packet,std::uint8_t* output,void* image,void* first,void* second,void* const* apis,unsigned csr){
    (void)mode;auto storage=std::make_unique<MapFrameProbe>();auto& f=*storage;auto& c=f.c;f.schema();std::size_t offset=0;for(auto& field:c.fields){std::memcpy(field.data,packet+offset,field.size);offset+=field.size;}f.setup();c.draw.fill(0xa5);
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.draw.size(),nullptr};writer.advance=&writer.cursor;unsigned route=0;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& field:c.fields)if(field.address>=B&&field.address<B+0x1000000)std::memcpy(base+field.address-B,field.data,field.size);
        const auto write=[&](unsigned r,const void* source,std::size_t n){std::memcpy(base+r,source,n);};
        write(0x2e7f80,&writer.cursor,8);write(0x2e7f88,&writer.end,8);auto* cursor=base+0x2e7f80;write(0x2e7f90,&cursor,8);base[0x2e8200]=0;
        auto* locals=f.locals.data()+0x100;const auto constant=[&](int offset,float value){std::memcpy(locals+offset,&value,4);};
        constant(-0x58,.5f);constant(-0x70,-0.f);constant(-0x80,100.f);constant(-0x7c,1.f);constant(-0x78,3.f);constant(-0x74,2.f);
        constant(-0x5c,1000.f);constant(-0x48,std::bit_cast<float>(0x3c8efa35u));constant(0xf0,std::bit_cast<float>(0x3fc90fdbu));
        constant(0x1bc,std::bit_cast<float>(0x3bb400b4u));constant(0x70,100000.f);constant(0x6698,1440.f);constant(0x66a8,12.f);
        constant(0x18,std::bit_cast<float>(0x40233333u));constant(0x30,.7f);
        f.route=map_frame_original_stage(image,locals);
        for(auto& field:c.fields)if(field.address>=B&&field.address<B+0x1000000)std::memcpy(field.data,base+field.address-B,field.size);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        const neptune::object_catalog::Remote remote{0,0,remote_read,fail};const neptune::object_catalog::Memory memory{nullptr,allocate,reallocate};
        Q::ItemDrawContext common{c.frame,c.tasks.selected,c.references,c.spatial,c.clusters,c.catalog,remote,memory,c.options,c.projection,c.camera,c.metrics,c.selected,c.display,c.hotkeys,c.bones,c.items,writer};
        c.scenes.scenes={first,second};G::OcclusionApi engine{reinterpret_cast<G::Occluded>(apis[0]),reinterpret_cast<G::OccludedPacket>(apis[1]),reinterpret_cast<G::OccludedPacket>(apis[2]),reinterpret_cast<G::OccludedPacket>(apis[3])};
        G::OcclusionContext geometry{c.publication,c.tasks.world.valid,c.scenes,engine};Q::ActorVisibilityContext visibility{c.projection,c.derived,c.camera,c.metrics,c.view.origin,geometry};
        neptune::web_radar_producer::Context radar{c.radar_state,c.radar,c.actor_table,c.frame,c.tasks,c.object_tasks,c.identities,c.tracked,c.options,c.actors.selected_identity,c.bounds,c.sharing,c.peers};
        Q::ActorDrawContext drawing{common,visibility,radar,c.actors,c.motion,c.object,c.view,c.state,c.aim,c.fonts,c.blocked,c.ticks,c.divisor,c.center_x,c.center_y};Q::MapActorContext actors{drawing,f.map};Q::MapFrameContext context{actors,f.followup,f.render,f.post,c.catalog.cache};
        f.route=static_cast<unsigned>(Q::draw_map_frame(context));
    }
    route=_mm_getcsr();_mm_setcsr(old);const auto size=static_cast<std::uint32_t>(writer.cursor-c.draw.data());std::memcpy(output,&size,4);std::memcpy(output+4,&route,4);std::memcpy(output+8,c.draw.data(),c.draw.size());
    c.normalize();offset=0;for(auto& field:c.fields){std::memcpy(packet+offset,field.data,field.size);offset+=field.size;}
}
extern "C" __declspec(dllexport) void map_frame_diagnostics(){
    AddVectoredExceptionHandler(1,+[](EXCEPTION_POINTERS* e)->LONG{
        if(e->ExceptionRecord->ExceptionCode==0xc0000005u){std::fprintf(stderr,"map exception rip=%llx address=%llx\n",static_cast<unsigned long long>(e->ContextRecord->Rip),static_cast<unsigned long long>(e->ExceptionRecord->ExceptionInformation[1]));std::fflush(stderr);}return EXCEPTION_CONTINUE_SEARCH;});
}
