#include "direct_launch_probe.cpp"
#include "launch_preparation.hpp"
namespace {
struct PreparationContext:DirectContext{
    Q::LaunchOriginState origin{};Q::LaunchPreparationState preparation{};Q::LaunchPreparedFrame prepared{};neptune::business::ActorTable table{};std::array<Q::Actor,72> buckets{};
    void schema(){DirectContext::schema();
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c5c40,origin.predicted_time);F(0x2c5c44,origin.predicted_valid);F(0x2c5c45,origin.predicted_selected);F(0x2c5c46,origin.local_locked);F(0x2c5c48,origin.local_position);F(0x2c5c54,origin.held_since);
        F(0x2c5c58,origin.frozen);F(0x2c5c59,origin.queued);F(0x2c5c60,origin.frozen_position);F(0x2c5c70,origin.matrix);F(0x2c5cb0,origin.pitch);F(0x2c5cb4,origin.yaw);F(0x2c5cc0,origin.cached);
        F(0x2c5d08,preparation.velocity);F(0x2c5d18,preparation.last_position);F(0x2c5d24,preparation.last_time);F(0x2c5d28,preparation.velocity_valid);F(0x20ad94,preparation.duration);F(0x2d23c8,bones.selected_vector);F(0x2a6fd8,table.buckets);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x7000,prepared.parameters);F(0x7600,prepared.enabled);F(0x7601,prepared.automatic_release);F(0x7602,prepared.valid);F(0x7604,prepared.path_color);F(0x7606,prepared.target_color);F(0x7608,prepared.hit_color);F(0x760c,prepared.hit_radius);F(0x7610,prepared.hit_style);F(0x10000,buckets);
#undef F
    }
    void pointers(bool native){
        const auto remap=[&](Q::Actor*& p){if(!p)return;const auto n=reinterpret_cast<std::uint64_t>(p);if(native)p=reinterpret_cast<Q::Actor*>(reinterpret_cast<std::uint8_t*>(buckets.data())+n-(P+0x10000));else p=reinterpret_cast<Q::Actor*>(n-reinterpret_cast<std::uint64_t>(buckets.data())+P+0x10000);};
        remap(table.buckets);for(auto& actor:buckets)remap(actor.next);
    }
};
}
extern "C" void launch_preparation_original_stage(void*,void*);
asm(".text\n.globl launch_preparation_original_stage\nlaunch_preparation_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxor %esi,%esi\nlea 0x5f38f(%rcx),%r11\ncall launch_preparation_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "launch_preparation_stage_enter:\nsub $64,%rsp\nxorps %xmm10,%xmm10\nmovss 0x6704(%rbp),%xmm6\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned launch_preparation_schema(std::uint64_t* out){auto p=std::make_unique<PreparationContext>();auto& c=*p;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned launch_preparation_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto p=std::make_unique<PreparationContext>();auto& c=*p;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.pointers(true);
    if(c.aim.target)c.aim.target=&c.actor;
    if(c.frame.selection.actor)c.frame.selection.actor=&c.selected_actor;
    G::OcclusionApi api{};G::OcclusionContext geometry{c.publication,c.world_valid,c.scenes,api};neptune::draw::Writer writer{};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        auto* metadata=&c.metadata;std::memcpy(base+0x2a7578,&metadata,8);auto* rbp=c.locals.data()+0x100;const auto local=[&](std::ptrdiff_t at,const auto& value){std::memcpy(rbp+at,&value,sizeof(value));};
        local(-0x7c,1.f);local(-0x5c,1000.f);local(-0x58,.5f);local(-0x48,std::bit_cast<float>(0x3c8efa35u));local(-0x10,4.f);local(0x30,.7f);local(0x98,5.f);local(0xb8,10.f);local(0x6704,2120.f);local(0xef0,c.prepared.parameters);
        launch_preparation_original_stage(image,rbp);
        const auto take=[&](std::ptrdiff_t at,auto& value){std::memcpy(&value,rbp+at,sizeof(value));};take(0xef0,c.prepared.parameters);take(0x66a8,c.prepared.enabled);take(0x6700,c.prepared.automatic_release);take(0x6698,c.prepared.valid);take(0xe0,c.prepared.path_color);take(-0x5c,c.prepared.target_color);take(0x90,c.prepared.hit_color);take(0xac,c.prepared.hit_radius);take(-0x43,c.prepared.hit_style);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::AimControllerContext controller{c.controller,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::AimActivationContext activation{c.flags,c.state,c.local,c.smoothing,controller,c.aim,c.bones,c.vehicle,c.projectile,c.selected_valid,c.enabled,c.menu,c.keys,geometry,writer};
        Q::DirectLaunchContext common{c.direct,c.launch,activation,c.selected};Q::LaunchPreparationContext context{c.origin,c.preparation,c.prepared,common,c.table};Q::prepare_trajectory_launch(context);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);c.pointers(false);
    if(c.aim.target)c.aim.target=reinterpret_cast<Q::Actor*>(P+0x2000);
    if(c.frame.selection.actor)c.frame.selection.actor=reinterpret_cast<Q::Actor*>(P+0x5000);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
