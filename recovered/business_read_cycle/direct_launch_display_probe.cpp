#include "direct_launch_probe.cpp"
namespace {
struct DisplayContext:DirectContext{
    Q::DirectLaunchDisplayState display{};std::int32_t language{};std::array<std::uint8_t,4096> commands{};
    void schema(){DirectContext::schema();fields.push_back({B+0x2a7650,sizeof(display.text),display.text.data()});fields.push_back({B+0x28eff4,sizeof(language),&language});
        for(auto& f:fields)if(f.address==P+0x400){f.size=sizeof(commands);f.data=commands.data();}
    }
};
}
extern "C" void direct_launch_display_original_stage(void*,void*);
asm(".text\n.globl direct_launch_display_original_stage\ndirect_launch_display_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxor %esi,%esi\nmov $1,%r13d\nmov %rcx,%r15\nlea 0x5fc58(%rcx),%r11\ncall direct_launch_display_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "direct_launch_display_stage_enter:\nsub $96,%rsp\nxorps %xmm10,%xmm10\nmovss 0(%rbp),%xmm11\nmovss 4(%rbp),%xmm8\nmovss 0x6700(%rbp),%xmm9\nmovss 0x6704(%rbp),%xmm12\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned direct_launch_display_schema(std::uint64_t* out){auto p=std::make_unique<DisplayContext>();auto& c=*p;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned direct_launch_display_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto p=std::make_unique<DisplayContext>();auto& c=*p;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}active=&c;
    if(c.aim.target)c.aim.target=&c.actor;
    if(c.frame.selection.actor)c.frame.selection.actor=&c.selected_actor;
    c.keys.async_state=&candidate_key;
    G::OcclusionApi api{};G::OcclusionContext geometry{c.publication,c.world_valid,c.scenes,api};neptune::draw::Writer writer{c.commands.data(),c.commands.data()+c.capacity,nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto put=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};put(0x10b620,&native_key);put(0x2e7f80,writer.cursor);put(0x2e7f88,writer.end);put(0x2e7f90,base+0x2e7f80);
        auto* rbp=c.locals.data()+0x100;const auto local=[&](std::ptrdiff_t at,const auto& value){std::memcpy(rbp+at,&value,sizeof(value));};
        local(-0x80,100.f);local(-0x74,2.f);local(-0x58,.5f);local(-0x10,4.f);local(-8,.25f);local(0x68,20.f);local(0x70,30.f);local(0x9c,6.f);
        local(0x80,std::array<std::uint32_t,4>{0x7fffffff,0x7fffffff,0x7fffffff,0x7fffffff});local(0,c.launch.origin);local(0x100,c.launch.target);local(0x1d0,c.launch.endpoint);local(0x6700,c.launch.time);local(0x6704,c.launch.limit);
        direct_launch_display_original_stage(image,rbp);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        Q::AimControllerContext controller{c.controller,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::AimActivationContext activation{c.flags,c.state,c.local,c.smoothing,controller,c.aim,c.bones,c.vehicle,c.projectile,c.selected_valid,c.enabled,c.menu,c.keys,geometry,writer};
        Q::DirectLaunchContext context{c.direct,c.launch,activation,c.selected};Q::display_direct_launch(context,c.display,c.language);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);active=nullptr;c.draw_size=static_cast<unsigned>(writer.cursor-c.commands.data());
    if(c.aim.target)c.aim.target=reinterpret_cast<Q::Actor*>(P+0x2000);
    if(c.frame.selection.actor)c.frame.selection.actor=reinterpret_cast<Q::Actor*>(P+0x5000);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
