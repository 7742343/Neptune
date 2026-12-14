// Test-only CPU boundary adapter, not included in production.
#include "final_target.hpp"
#include <vector>
#include <memory>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;};
struct Context {
    Q::FinalTargetState state{};Q::MotionHistory motion{};Q::FinalControlState controls{};
    Q::VehiclePartCandidate vehicle{};Q::ProjectileCandidate projectile{};
    Q::ActorDrawState actors{};Q::ActorAimState aim{};std::uint8_t valid{};
    neptune::frame_reads::World world{};Q::SelectedProjectionState selected{};
    Q::Actor actor{};neptune::frame_reads::Primary node{};std::uint32_t held{};
    std::vector<Field> fields;alignas(16) std::array<std::uint8_t,0x1000> locals{};
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a7580,state.auxiliary);F(0x2a7581,state.vehicle_selected);F(0x2a7582,state.forced_actor);
        F(0x2a7588,state.position);F(0x2a7594,state.distance);F(0x20ad54,state.selected_bone);
        F(0x287780,motion);F(0x20ad50,controls.preferred_bone_mask);F(0x2c3e34,actors.score);F(0x2c3e50,actors.prefer_downed);
        F(0x2a6fe8,aim.target);F(0x2c3e94,valid);F(0x28774c,world.fallback_count);F(0x2a64b0,world.index_a);F(0x2a64b4,world.index_b);F(0x2a7aa8,selected.position);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,actor);F(0x1000,node);F(0x2000,vehicle.address);F(0x2008,vehicle.position);F(0x2014,vehicle.score);F(0x2018,projectile.node);F(0x2020,projectile.score);F(0x2024,held);
#undef F
    }
    void relocate(){if(aim.target)aim.target=&actor;if(projectile.node)projectile.node=&node;}
    void normalize(){if(aim.target)aim.target=reinterpret_cast<Q::Actor*>(P);if(projectile.node)projectile.node=reinterpret_cast<neptune::frame_reads::Primary*>(P+0x1000);}
};
}
extern "C" unsigned final_target_original_stage(void*,void*,unsigned*);
asm(".text\n.globl final_target_original_stage\nfinal_target_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nmov (%r8),%edi\nxor %r15d,%r15d\nmov $1,%r13d\nlea 0x5e02a(%rcx),%r11\ncall final_target_stage_enter\nmovzbl %dil,%eax\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "final_target_stage_enter:\nsub $32,%rsp\nxorps %xmm10,%xmm10\nmovss -0x80(%rbp),%xmm14\nmovss -0x7c(%rbp),%xmm9\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned final_target_schema(std::uint64_t* out){auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned final_target_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.relocate();
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        auto* rbp=c.locals.data()+0x100;const auto local=[&](std::ptrdiff_t at,const auto& value){std::memcpy(rbp+at,&value,sizeof(value));};
        local(-0x80,100.f);local(-0x7c,c.vehicle.position[2]);local(-0x5c,1000.f);
        local(0xd8,c.vehicle.address);local(0xe0,c.vehicle.score);local(0xac,c.vehicle.position[0]);local(0x120,c.vehicle.position[1]);
        local(0x10,c.projectile.node);local(0x1e0,c.projectile.score);
        c.held=final_target_original_stage(image,rbp,&c.held);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::FinalTargetContext context{c.state,c.motion,c.controls,c.vehicle,c.projectile,c.actors,c.aim,c.valid,c.world,c.selected};c.held=Q::select_final_target(context,c.held!=0);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);c.normalize();offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
