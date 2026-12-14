// Test-only original native slice adapter. No original-code calls in production.
#include "retained_target.hpp"
#include <memory>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    Q::RetainedTargetState state{};neptune::frame_reads::State frame{};
    neptune::frame_results::Outputs camera{};std::uint8_t menu{};
    neptune::config::Storage options{};neptune::ui::interaction::Keys keys{};
    neptune::position_sharing::State sharing{};neptune::web_radar_producer::PeerView peers{};
    Q::PostPrimaryState post{};Q::ActorAimState aim{};Q::VehicleCandidate vehicle{};Q::ActorDrawState draw{};
    Q::Actor old_actor{},new_actor{};neptune::frame_reads::Primary old_vehicle{},new_vehicle{};
    Q::RetainedTargetDecision decision{};Q::RetainedTargetPosition result{};
    float limit{};std::array<float,3> origin{};std::vector<Field> fields;
    alignas(16) std::array<std::uint8_t,0x6900> locals{};
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x20adb0,state.kind);F(0x2c77f8,state.actor);F(0x2c7800,state.vehicle);
        F(0x2c7808,state.peer_position);F(0x2c7814,state.peer_index);F(0x2c7815,state.previous_q);F(0x2c7816,state.previous_e);
        F(0x2c3e08,post.peer.position);F(0x2c3e14,post.peer.horizontal_error);F(0x2c3e18,post.peer.index);F(0x2c3e19,post.peer.valid);
        F(0x2c3e20,post.marker.position);F(0x2c3e2c,post.marker.horizontal_error);F(0x2c3e30,post.marker.valid);
        F(0x2a6fe8,aim.target);F(0x2c3e34,draw.score);F(0x2a7aa8,origin);
        F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,old_actor);F(0x1000,new_actor);F(0x2000,old_vehicle);F(0x3000,new_vehicle);
        F(0x4000,vehicle.node);F(0x4008,vehicle.horizontal_error);F(0x4010,decision);
        F(0x4020,limit);F(0x5000,result.point);F(0x500c,result.preview_kind);
#undef F
    }
    void relocate(){if(state.actor)state.actor=&old_actor;if(state.vehicle)state.vehicle=&old_vehicle;if(aim.target)aim.target=&new_actor;if(vehicle.node)vehicle.node=&new_vehicle;}
    void normalize(){
        if(state.actor)state.actor=reinterpret_cast<Q::Actor*>(state.actor==&old_actor?P:P+0x1000);
        if(state.vehicle)state.vehicle=reinterpret_cast<neptune::frame_reads::Primary*>(state.vehicle==&old_vehicle?P+0x2000:P+0x3000);
        if(aim.target)aim.target=reinterpret_cast<Q::Actor*>(P+0x1000);
        if(vehicle.node)vehicle.node=reinterpret_cast<neptune::frame_reads::Primary*>(P+0x3000);
    }
};
}
extern "C" void retained_position_original_stage(void*,void*);
asm(".text\n.globl retained_position_original_stage\nretained_position_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nmovzbl 0x20adb0(%rcx),%r8d\nmovzbl 0x66a8(%rbp),%r9d\nmovzbl -0x43(%rbp),%esi\nmovzbl -0x44(%rbp),%r13d\nmovzbl 0x6699(%rbp),%edi\nmovzbl 0x2c3e19(%rcx),%edx\nxor %r11d,%r11d\nxorps %xmm10,%xmm10\nlea 0x63186(%rcx),%rax\ncall retained_position_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "retained_position_stage_enter:\nsub $32,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned retained_position_schema(std::uint64_t* out){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(auto& f:c->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) unsigned retained_position_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.relocate();const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        auto* rbp=c.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(0x60,c.limit);put(0xe4,c.vehicle.horizontal_error);put(0x1e8,c.vehicle.node);
        put(0x66a8,c.decision.primary);put(-0x43,c.decision.vehicle);put(-0x44,c.decision.marker);put(0x6699,c.decision.any);
        retained_position_original_stage(image,rbp);std::memcpy(c.result.point.data(),rbp-0x40,12);std::memcpy(&c.result.preview_kind,rbp+0x6698,1);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::RetainedTargetContext context{c.state,c.frame,c.camera,c.menu,c.options,c.keys,c.sharing,c.peers,c.post,c.aim,c.vehicle};
        c.result=Q::select_retained_position(context,c.decision,c.limit,c.draw);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);c.normalize();
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
