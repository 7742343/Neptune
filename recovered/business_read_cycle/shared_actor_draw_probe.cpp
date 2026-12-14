// Verification-only adapter; native original code is never a production dependency.
#include "actor_draw_probe.cpp"
#include "shared_actor_draw.hpp"
namespace {
struct SharedProbe {
    Context c;Q::PostPrimaryState post{};std::array<std::uint8_t,0x6900> locals{};
    void schema(){c.schema();
#define F(r,v) c.fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x296840,c.sharing);F(0x2c1710,c.peers.points);F(0x2c1df0,c.peers.count);F(0x2c1df4,post.buffer);
        F(0x2a64f8,c.frame.entity.immediate);F(0x287687,c.frame.selection.blocked);F(0x2a64b0,c.frame.world.index_a);F(0x2a64b4,c.frame.world.index_b);
#undef F
    }
    void setup(){c.setup();}
};
}
extern "C" unsigned shared_original_stage(void*,void*);
asm(".text\n.globl shared_original_stage\nshared_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nmov $1,%r12d\nmov $31,%edi\nlea 0x5b05d(%rcx),%r11\ncall shared_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "shared_stage_enter:\nsub $64,%rsp\nxor %eax,%eax\nxorps %xmm10,%xmm10\nmovss -0x18(%rbp),%xmm6\nmovss 0x64(%rbp),%xmm14\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned shared_actor_draw_schema(std::uint64_t* out){auto f=std::make_unique<SharedProbe>();f->schema();unsigned i=0,offset=0;for(auto& field:f->c.fields){out[i++]=field.address;out[i++]=field.size;out[i++]=offset;offset+=field.size;}return static_cast<unsigned>(f->c.fields.size());}
extern "C" __declspec(dllexport) void shared_actor_draw_probe(unsigned mode,std::uint8_t* packet,std::uint8_t* output,void* image,void* first,void* second,void* const* apis,unsigned csr){
    (void)mode;auto storage=std::make_unique<SharedProbe>();auto& f=*storage;auto& c=f.c;f.schema();std::size_t offset=0;for(auto& field:c.fields){std::memcpy(field.data,packet+offset,field.size);offset+=field.size;}f.setup();c.draw.fill(0xa5);
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.draw.size(),nullptr};writer.advance=&writer.cursor;unsigned route=0;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& field:c.fields)if(field.address>=B&&field.address<B+0x1000000)std::memcpy(base+field.address-B,field.data,field.size);
        const auto write=[&](unsigned r,const void* source,std::size_t n){std::memcpy(base+r,source,n);};
        write(0x2e7f80,&writer.cursor,8);write(0x2e7f88,&writer.end,8);auto* cursor=base+0x2e7f80;write(0x2e7f90,&cursor,8);base[0x2e8200]=0;
        auto* locals=f.locals.data()+0x100;const auto constant=[&](int offset,float value){std::memcpy(locals+offset,&value,4);};
        constant(-0x18,.8f);constant(-0x58,.5f);constant(-0x70,-0.f);constant(0xb4,.05f);constant(0x64,100.f);
        route=shared_original_stage(image,locals);
        for(auto& field:c.fields)if(field.address>=B&&field.address<B+0x1000000)std::memcpy(field.data,base+field.address-B,field.size);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        const neptune::object_catalog::Remote remote{0,0,remote_read,fail};const neptune::object_catalog::Memory memory{nullptr,allocate,reallocate};
        Q::ItemDrawContext common{c.frame,c.tasks.selected,c.references,c.spatial,c.clusters,c.catalog,remote,memory,c.options,c.projection,c.camera,c.metrics,c.selected,c.display,c.hotkeys,c.bones,c.items,writer};
        c.scenes.scenes={first,second};G::OcclusionApi engine{reinterpret_cast<G::Occluded>(apis[0]),reinterpret_cast<G::OccludedPacket>(apis[1]),reinterpret_cast<G::OccludedPacket>(apis[2]),reinterpret_cast<G::OccludedPacket>(apis[3])};
        G::OcclusionContext geometry{c.publication,c.tasks.world.valid,c.scenes,engine};Q::ActorVisibilityContext visibility{c.projection,c.derived,c.camera,c.metrics,c.view.origin,geometry};
        neptune::web_radar_producer::Context radar{c.radar_state,c.radar,c.actor_table,c.frame,c.tasks,c.object_tasks,c.identities,c.tracked,c.options,c.actors.selected_identity,c.bounds,c.sharing,c.peers};
        Q::ActorDrawContext drawing{common,visibility,radar,c.actors,c.motion,c.object,c.view,c.state,c.aim,c.fonts,c.blocked,c.ticks,c.divisor,c.center_x,c.center_y};Q::SharedActorDrawContext context{drawing,f.post};
        Q::draw_shared_actors(context);
    }
    route=_mm_getcsr();_mm_setcsr(old);const auto size=static_cast<std::uint32_t>(writer.cursor-c.draw.data());std::memcpy(output,&size,4);std::memcpy(output+4,&route,4);std::memcpy(output+8,c.draw.data(),c.draw.size());
    c.normalize();offset=0;for(auto& field:c.fields){std::memcpy(packet+offset,field.data,field.size);offset+=field.size;}
}
