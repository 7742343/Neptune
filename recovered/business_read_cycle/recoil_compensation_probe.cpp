#include "direct_launch_probe.cpp"
#include "recoil_compensation.hpp"
namespace {
struct RecoilContext:DirectContext{
    Q::RecoilCompensationState recoil{};std::array<float,2> scalars{};
    void schema(){DirectContext::schema();
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x20ada4,recoil.previous);F(0x2c77c4,recoil.vertical_remainder);F(0x2c77c8,recoil.horizontal_remainder);F(0x2c77d0,recoil.jitter_stamp);F(0x2c77d8,recoil.jitter_current);F(0x2c77e0,recoil.jitter_previous);F(0x2c77e8,recoil.jitter_angle);F(0x2c77f0,recoil.jitter_applied);F(0x2876d0,scalars);
#undef F
    }
};
}
extern "C" void recoil_compensation_original_stage(void*,void*);
asm(".text\n.globl recoil_compensation_original_stage\nrecoil_compensation_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxor %esi,%esi\nlea 0x6296b(%rcx),%r11\ncall recoil_compensation_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "recoil_compensation_stage_enter:\nsub $96,%rsp\nxorps %xmm10,%xmm10\nmovzbl 0x6690(%rbp),%r9d\nmovss -0x1c(%rbp),%xmm11\nmovss -0x70(%rbp),%xmm8\nmovdqa 0x80(%rbp),%xmm12\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned recoil_compensation_schema(std::uint64_t* out){auto p=std::make_unique<RecoilContext>();auto& c=*p;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned recoil_compensation_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto p=std::make_unique<RecoilContext>();auto& c=*p;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    if(c.aim.target)c.aim.target=&c.actor;
    if(c.frame.selection.actor)c.frame.selection.actor=&c.selected_actor;
    const G::OcclusionApi api{};G::OcclusionContext geometry{c.publication,c.world_valid,c.scenes,api};neptune::draw::Writer writer{};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        auto* rbp=c.locals.data()+0x100;const auto local=[&](std::ptrdiff_t at,const auto& v){std::memcpy(rbp+at,&v,sizeof(v));};
        local(-0x80,100.f);local(-0x70,-0.f);local(-0x1c,std::bit_cast<float>(0x40490fdbu));local(0x80,std::array<std::uint32_t,4>{0x7fffffff,0x7fffffff,0x7fffffff,0x7fffffff});local(0xb0,10000.f);local(0x22c,300.f);local(0x6690,c.launch.controller_used);
        recoil_compensation_original_stage(image,rbp);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::AimControllerContext controller{c.controller,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::AimActivationContext activation{c.flags,c.state,c.local,c.smoothing,controller,c.aim,c.bones,c.vehicle,c.projectile,c.selected_valid,c.enabled,c.menu,c.keys,geometry,writer};
        Q::DirectLaunchContext common{c.direct,c.launch,activation,c.selected};Q::update_recoil_compensation(common,c.recoil,c.scalars);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);
    if(c.aim.target)c.aim.target=reinterpret_cast<Q::Actor*>(P+0x2000);
    if(c.frame.selection.actor)c.frame.selection.actor=reinterpret_cast<Q::Actor*>(P+0x5000);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
