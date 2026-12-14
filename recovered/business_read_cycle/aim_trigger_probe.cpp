// Reuse only the test adapter's common ownership/real API boundary schema.
#include "aim_activation_probe.cpp"
#include "aim_trigger.hpp"
#include <bit>
namespace {
struct TriggerContext:Context{
    Q::AimTriggerState trigger{};Q::PostReadGate gate{};
    void schema(){Context::schema();
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x20ad80,trigger.last_ammunition);F(0x20ad88,trigger.last_fire_ticks);F(0x2c43e0,trigger.next);F(0x2c43e4,trigger.count);F(0x2c43f0,trigger.polygons);
        for(unsigned i=0;i<64;++i){F(0x2c3fe0+i*16,trigger.history[i].ticks);F(0x2c3fe8+i*16,trigger.history[i].accepted);}
        F(0x287770,view.origin);F(0x287740,derived.basis[0]);
#undef F
        fields.push_back({P+0x9000,sizeof(gate),&gate});
    }
};
}
extern "C" unsigned aim_trigger_original_stage(void*,void*);
asm(".text\n.globl aim_trigger_original_stage\naim_trigger_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxor %esi,%esi\nmov $1,%r13d\nlea 0x2a7588(%rcx),%r12\nlea 0x5ed57(%rcx),%r11\ncall aim_trigger_stage_enter\nmovzbl %r14b,%eax\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "aim_trigger_stage_enter:\nsub $96,%rsp\nxorps %xmm10,%xmm10\nmovzbl 0x66b0(%rbp),%r14d\nmovss 8(%r12),%xmm9\nmovd %xmm9,%eax\nmovss 0x2c(%rbp),%xmm13\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned aim_trigger_schema(std::uint64_t* out){auto storage=std::make_unique<TriggerContext>();auto& c=*storage;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned aim_trigger_probe(std::uint8_t* packet,void* image,void* first,void* second,void* const* functions,unsigned csr){
    auto storage=std::make_unique<TriggerContext>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}active=&c;
    if(c.aim.target)c.aim.target=&c.actor;
    c.device.driver.check=&candidate_driver;c.keys.async_state=&candidate_key;c.scenes.scenes={first,second};
    const G::OcclusionApi api{reinterpret_cast<G::Occluded>(functions[0]),reinterpret_cast<G::OccludedPacket>(functions[1]),reinterpret_cast<G::OccludedPacket>(functions[2]),reinterpret_cast<G::OccludedPacket>(functions[3])};
    G::OcclusionContext geometry{c.publication,c.world_valid,c.scenes,api};Q::ActorVisibilityContext visibility{c.projection,c.derived,c.camera,c.metrics,c.view.origin,geometry};
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.capacity,nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        auto* metadata=&c.metadata;std::memcpy(base+0x2a7578,&metadata,8);
        auto* rbp=c.locals.data()+0x100;const auto local=[&](std::ptrdiff_t at,const auto& value){std::memcpy(rbp+at,&value,sizeof(value));};
        local(-0x80,100.f);local(-0x7c,1.f);local(-0x78,3.f);local(-0x18,.8f);local(0x30,.7f);local(0x2c,25.f);local(0x1a8,std::bit_cast<float>(0x38d1b717u));
        local(0x80,std::array<std::uint32_t,4>{0x7fffffff,0x7fffffff,0x7fffffff,0x7fffffff});local(-0x30,c.gate.trigger_controls);local(0x66b0,c.local.controller_used);local(0x20,c.local.projected);
        c.local.controller_used=static_cast<std::uint8_t>(aim_trigger_original_stage(image,rbp));
        std::memcpy(&c.local.projected,rbp+0x20,sizeof(c.local.projected));
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::AimControllerContext controller{c.controller,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::AimActivationContext activation{c.flags,c.state,c.local,c.smoothing,controller,c.aim,c.bones,c.vehicle,c.projectile,c.selected_valid,c.enabled,c.menu,c.keys,geometry,writer};
        Q::AimTriggerContext context{c.trigger,activation,visibility,c.gate};Q::update_aim_trigger(context);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);active=nullptr;if(c.aim.target)c.aim.target=reinterpret_cast<Q::Actor*>(P+0x2000);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
