#include "launch_preparation_probe.cpp"
#include "launch_display.hpp"
namespace {
struct LaunchDisplayContext:PreparationContext{
    Q::LaunchPreviewState preview{};Q::LaunchLifecycleState lifecycle{};Q::trajectory::Slots slots{};Q::LaunchSearchRetention retention{};std::int32_t language{};std::uint8_t ready{};std::array<std::uint8_t,65536> commands{};
    void schema(){PreparationContext::schema();
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c76f8,retention.identity);F(0x2c7700,retention.stamp);F(0x28eff4,language);F(0x2a66c0,ready);F(0x2c5d30,preview);F(0x20ad90,lifecycle.last_mode);F(0x2d23c0,lifecycle.has_slots);F(0x20ae38,lifecycle.release_time);F(0x2d23e0,slots);
#undef F
        fields.push_back({P+0x50000,sizeof(commands),commands.data()});
    }
};
}
extern "C" void launch_display_original_stage(void*,void*);
asm(".text\n.globl launch_display_original_stage\nlaunch_display_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxor %esi,%esi\nmov $1,%edi\nlea 0x610d0(%rcx),%r11\ncall launch_display_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "launch_display_stage_enter:\nsub $96,%rsp\nxorps %xmm10,%xmm10\nmovss 0x6710(%rbp),%xmm2\nmov 0x6708(%rbp),%r9d\nmovzbl 0x670c(%rbp),%r14d\nmov $2,%r10d\n"
    "movzbl 0x6698(%rbp),%r15d\nmovzbl 0x66a8(%rbp),%r13d\nmovzbl 0x6700(%rbp),%r12d\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned launch_display_schema(std::uint64_t* out){auto p=std::make_unique<LaunchDisplayContext>();auto& c=*p;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned launch_display_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto p=std::make_unique<LaunchDisplayContext>();auto& c=*p;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.pointers(true);
    if(c.aim.target)c.aim.target=&c.actor;
    if(c.frame.selection.actor)c.frame.selection.actor=&c.selected_actor;
    const G::OcclusionApi api{};G::OcclusionContext geometry{c.publication,c.world_valid,c.scenes,api};
    G::HitContext hits{c.publication,c.world_valid,c.scenes,nullptr,nullptr};neptune::draw::Writer writer{c.commands.data(),c.commands.data()+c.capacity,nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto put=[&](unsigned r,const auto& v){std::memcpy(base+r,&v,sizeof(v));};put(0x2e7f80,writer.cursor);put(0x2e7f88,writer.end);put(0x2e7f90,base+0x2e7f80);
        auto* rbp=c.locals.data()+0x100;const auto local=[&](std::ptrdiff_t at,const auto& value){std::memcpy(rbp+at,&value,sizeof(value));};
        local(-0x7c,1.f);local(-0x74,2.f);local(-0x78,3.f);local(-0x58,.5f);local(-0x10,4.f);local(0xb4,.05f);local(0xb8,10.f);local(0x1ac,150.f);local(0x6c,1.5f);local(0x1a8,std::bit_cast<float>(0x38d1b717u));local(0x60,std::bit_cast<float>(0x7f7fffffu));local(0x74,-1.f);
        local(0xe0,c.prepared.path_color);local(-0x5c,c.prepared.target_color);local(0x90,c.prepared.hit_color);local(0xac,c.prepared.hit_radius);local(-0x43,c.prepared.hit_style);
        local(0x6708,c.preview.sample_count);local(0x670c,c.preview.found);local(0x6710,c.preview.time);
        local(0xef0,c.prepared.parameters);local(0x6698,c.prepared.valid);local(0x66a8,c.prepared.enabled);local(0x6700,c.prepared.automatic_release);local(0,c.launch.origin);
        launch_display_original_stage(image,rbp);std::memcpy(c.launch.origin.data(),rbp,12);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        Q::AimControllerContext controller{c.controller,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::AimActivationContext activation{c.flags,c.state,c.local,c.smoothing,controller,c.aim,c.bones,c.vehicle,c.projectile,c.selected_valid,c.enabled,c.menu,c.keys,geometry,writer};
        Q::DirectLaunchContext common{c.direct,c.launch,activation,c.selected};Q::LaunchPreparationContext preparation{c.origin,c.preparation,c.prepared,common,c.table};
        Q::LaunchPreviewContext context{preparation,c.preview,c.lifecycle,c.slots,hits};Q::display_trajectory_launch(context,c.retention,c.ready,c.language);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);c.pointers(false);c.draw_size=static_cast<unsigned>(writer.cursor-c.commands.data());
    if(c.aim.target)c.aim.target=reinterpret_cast<Q::Actor*>(P+0x2000);
    if(c.frame.selection.actor)c.frame.selection.actor=reinterpret_cast<Q::Actor*>(P+0x5000);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}

