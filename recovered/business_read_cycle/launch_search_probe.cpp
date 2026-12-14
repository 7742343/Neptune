#include "launch_display_probe.cpp"
#include "launch_search.hpp"
extern "C" unsigned long _tls_index;
namespace {
struct LaunchSearchContext:LaunchDisplayContext{
    Q::LaunchSearchState search{};std::uint8_t allow_selected{};
    void schema(){LaunchDisplayContext::schema();
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c7708,search.retained_pitch);F(0x2c770c,search.retained_yaw);F(0x2c7710,search.retained_point);F(0x2c7720,search.candidate);F(0x2c7728,search.distance_limit);F(0x2c772c,search.preferred_identity);
        F(0x20ad98,search.best_metric);F(0x20ad9c,search.lowest_pitch);F(0x20ada0,search.highest_pitch);F(0x2c7760,search.solution_identity);F(0x2c7764,search.solution_pitch);F(0x2c7768,search.solution_yaw);F(0x2c776c,search.solution_point);F(0x2c7778,search.projected);F(0x2c7780,search.projected_valid);F(0x28769c,allow_selected);
#undef F
    }
    void pointers(bool native){PreparationContext::pointers(native);if(!search.candidate)return;const auto n=reinterpret_cast<std::uint64_t>(search.candidate);search.candidate=reinterpret_cast<Q::Actor*>(native?reinterpret_cast<std::uint64_t>(buckets.data())+n-(P+0x10000):n-reinterpret_cast<std::uint64_t>(buckets.data())+P+0x10000);}
};
}
extern "C" void launch_search_original_stage(void*,void*);
asm(".text\n.globl launch_search_original_stage\nlaunch_search_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxor %esi,%esi\nmov $1,%edi\nlea 0x61c23(%rcx),%r11\ncall launch_search_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "launch_search_stage_enter:\nsub $96,%rsp\nxorps %xmm10,%xmm10\nmovzbl 0x6698(%rbp),%r15d\nmovzbl 0x66a8(%rbp),%r13d\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned launch_search_schema(std::uint64_t* out){auto p=std::make_unique<LaunchSearchContext>();auto& c=*p;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned launch_search_probe(std::uint8_t* packet,void* image,void* first,void* second,G::Intersect intersect,G::GeometryTransform transform,G::Occluded query,unsigned csr){
    auto p=std::make_unique<LaunchSearchContext>();auto& c=*p;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.pointers(true);active=&c;c.keys.async_state=&candidate_key;
    if(c.aim.target)c.aim.target=&c.actor;
    if(c.frame.selection.actor)c.frame.selection.actor=&c.selected_actor;
    c.scenes.scenes={first,second};const G::OcclusionApi api{query,nullptr,nullptr,nullptr};G::OcclusionContext geometry{c.publication,c.world_valid,c.scenes,api};
    G::HitContext hits{c.publication,c.world_valid,c.scenes,intersect,transform};neptune::draw::Writer writer{c.commands.data(),c.commands.data()+c.capacity,nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto put=[&](unsigned r,const auto& v){std::memcpy(base+r,&v,sizeof(v));};put(0x2e7f80,writer.cursor);put(0x2e7f88,writer.end);put(0x2e7f90,base+0x2e7f80);put(0x10b620,&native_key);
        // Already-initialized function statics; preserve the original TLS test
        // and every instruction of the search/ballistic bodies.
        put(0x5eb838,_tls_index);put(0x2c7758,0x80000000u);put(0x2c77c0,0x80000000u);put(0x2c7730,std::array<int,9>{4,3,5,2,6,1,7,0,8});put(0x2c7788,std::array<int,13>{6,5,7,4,8,3,9,2,10,1,11,0,12});
        auto* rbp=c.locals.data()+0x100;const auto local=[&](std::ptrdiff_t at,const auto& v){std::memcpy(rbp+at,&v,sizeof(v));};
        local(-0x80,100.f);local(-0x7c,1.f);local(-0x74,2.f);local(-0x70,-0.f);local(-0x58,.5f);local(-0x54,.2f);local(-0x48,std::bit_cast<float>(0x3c8efa35u));local(-0x1c,std::bit_cast<float>(0x40490fdbu));local(-0xc,15.f);
        local(0x34,18.f);local(0x60,std::bit_cast<float>(0x7f7fffffu));local(0x80,std::array<std::uint32_t,4>{0x7fffffff,0x7fffffff,0x7fffffff,0x7fffffff});local(0xa0,std::bit_cast<float>(0x40c90fdbu));local(0xd0,std::bit_cast<float>(0xc0490fdbu));local(0xe8,.1f);local(0x118,.35f);local(0x1f0,std::bit_cast<float>(0xc0c90fdbu));
        local(0xef0,c.prepared.parameters);local(0x6698,c.prepared.valid);local(0x66a8,c.prepared.enabled);local(0x6690,c.launch.controller_used);
        launch_search_original_stage(image,rbp);std::memcpy(&c.launch.controller_used,rbp+0x6690,1);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        Q::AimControllerContext controller{c.controller,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::AimActivationContext activation{c.flags,c.state,c.local,c.smoothing,controller,c.aim,c.bones,c.vehicle,c.projectile,c.selected_valid,c.enabled,c.menu,c.keys,geometry,writer};
        Q::DirectLaunchContext common{c.direct,c.launch,activation,c.selected};Q::LaunchPreparationContext preparation{c.origin,c.preparation,c.prepared,common,c.table};
        Q::LaunchPreviewContext context{preparation,c.preview,c.lifecycle,c.slots,hits};Q::search_trajectory_launch(context,c.retention,c.search,c.allow_selected);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);c.pointers(false);active=nullptr;c.draw_size=static_cast<unsigned>(writer.cursor-c.commands.data());
    if(c.aim.target)c.aim.target=reinterpret_cast<Q::Actor*>(P+0x2000);
    if(c.frame.selection.actor)c.frame.selection.actor=reinterpret_cast<Q::Actor*>(P+0x5000);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
