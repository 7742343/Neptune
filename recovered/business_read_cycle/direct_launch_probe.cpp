// Test-only adapter; the complete original launch code executes on EB2 CPU.
#include "aim_activation_probe.cpp"
#include "direct_launch.hpp"
#include <bit>
namespace {
struct DirectContext:Context{
    Q::DirectLaunchState direct{};Q::DirectLaunchFrame launch{};Q::SelectedProjectionState selected{};Q::Actor selected_actor{};unsigned route{};
    void schema(){Context::schema();
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c5c30,direct.solutions);F(0x2a7620,direct.scalar);F(0x2a7625,direct.expired);F(0x2a7630,direct.velocity);F(0x2a7aa8,selected.position);F(0x2a6fe0,frame.selection.actor);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x5000,selected_actor);F(0x6000,launch.controller_used);F(0x6010,launch.origin);F(0x6020,launch.target);F(0x6030,launch.endpoint);F(0x6040,launch.time);F(0x6044,launch.limit);F(0x6048,route);
#undef F
    }
};
}
extern "C" unsigned direct_launch_original_stage(void*,void*);
asm(".text\n.globl direct_launch_original_stage\ndirect_launch_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxor %esi,%esi\nmov $1,%r13d\nmov %rcx,%r15\nlea 0x5f2c7(%rcx),%r11\ncall direct_launch_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "direct_launch_stage_enter:\nsub $64,%rsp\nxorps %xmm10,%xmm10\nmovzbl 0x66b0(%rbp),%r14d\nmovss 0x2c(%rbp),%xmm14\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned direct_launch_schema(std::uint64_t* out){auto p=std::make_unique<DirectContext>();auto& c=*p;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned direct_launch_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto p=std::make_unique<DirectContext>();auto& c=*p;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}active=&c;
    if(c.aim.target)c.aim.target=&c.actor;
    if(c.frame.selection.actor)c.frame.selection.actor=&c.selected_actor;
    c.keys.async_state=&candidate_key;
    G::OcclusionApi api{};G::OcclusionContext geometry{c.publication,c.world_valid,c.scenes,api};neptune::draw::Writer writer{};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        auto* metadata=&c.metadata;std::memcpy(base+0x2a7578,&metadata,8);auto* key=&native_key;std::memcpy(base+0x10b620,&key,8);
        auto* rbp=c.locals.data()+0x100;const auto local=[&](std::ptrdiff_t at,const auto& value){std::memcpy(rbp+at,&value,sizeof(value));};
        local(-0x80,100.f);local(-0x7c,1.f);local(-0x74,2.f);local(-0x70,-0.f);local(-0x58,.5f);local(-0x54,.2f);local(-0x48,std::bit_cast<float>(0x3c8efa35u));local(-0x1c,std::bit_cast<float>(0x40490fdbu));local(-0xc,15.f);
        local(0x34,18.f);local(0x80,std::array<std::uint32_t,4>{0x7fffffff,0x7fffffff,0x7fffffff,0x7fffffff});local(0x90,std::bit_cast<float>(0x3c83126fu));local(0x98,5.f);local(0xa0,std::bit_cast<float>(0x40c90fdbu));local(0xa8,0.f);local(0xb8,10.f);local(0xd0,std::bit_cast<float>(0xc0490fdbu));local(0xe8,.1f);local(0x1c0,-.1f);local(0x1f0,std::bit_cast<float>(0xc0c90fdbu));local(0x2c,2.5f);
        local(0x66b0,c.local.controller_used);local(0x6690,c.launch.controller_used);local(0,c.launch.origin);local(0x100,c.launch.target);local(0x1d0,c.launch.endpoint);local(0x6700,c.launch.time);local(0x6704,c.launch.limit);
        c.route=direct_launch_original_stage(image,rbp);
        const auto take=[&](std::ptrdiff_t at,auto& value){std::memcpy(&value,rbp+at,sizeof(value));};take(0x6690,c.launch.controller_used);take(0,c.launch.origin);take(0x100,c.launch.target);take(0x1d0,c.launch.endpoint);take(0x6700,c.launch.time);take(0x6704,c.launch.limit);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::AimControllerContext controller{c.controller,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::AimActivationContext activation{c.flags,c.state,c.local,c.smoothing,controller,c.aim,c.bones,c.vehicle,c.projectile,c.selected_valid,c.enabled,c.menu,c.keys,geometry,writer};
        Q::DirectLaunchContext context{c.direct,c.launch,activation,c.selected};c.route=Q::prepare_direct_launch(context);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);active=nullptr;if(c.aim.target)c.aim.target=reinterpret_cast<Q::Actor*>(P+0x2000);if(c.frame.selection.actor)c.frame.selection.actor=reinterpret_cast<Q::Actor*>(P+0x5000);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
