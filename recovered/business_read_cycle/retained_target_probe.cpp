// Test-only original native slice adapter, never part of production.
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
    Q::PostPrimaryState post{};Q::ActorAimState aim{};Q::VehicleCandidate vehicle{};
    Q::Actor actor{};neptune::frame_reads::Primary node{};
    std::array<std::int16_t,256> async{};std::array<unsigned,7> result{};
    std::vector<std::int32_t> events;std::vector<Field> fields;
    alignas(16) std::array<std::uint8_t,0x6900> locals{};
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x20adb0,state.kind);F(0x2c77f8,state.actor);F(0x2c7800,state.vehicle);
        F(0x2c7808,state.peer_position);F(0x2c7814,state.peer_index);F(0x2c7815,state.previous_q);F(0x2c7816,state.previous_e);
        F(0x291b97,frame.chains.blocked);F(0x2a542d,frame.selection.scheduled);F(0x28769d,camera.detail_enabled);F(0x2e8204,menu);
        F(0x2a60e0,options.values);F(0x5eafd0,keys.samples);F(0x5eb0d0,keys.stable);
        F(0x296840,sharing.reserved_0000);F(0x2c1710,peers.points);F(0x2c1df0,peers.count);
        F(0x2c3e19,post.peer.valid);F(0x2c3e30,post.marker.valid);F(0x2a6fe8,aim.target);
        F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,actor);F(0x1000,node);F(0x2000,vehicle.node);F(0x2100,async);F(0x2400,result);
#undef F
    }
    void relocate(){if(state.actor)state.actor=&actor;if(state.vehicle)state.vehicle=&node;if(aim.target)aim.target=&actor;if(vehicle.node)vehicle.node=&node;}
    void normalize(){if(state.actor)state.actor=reinterpret_cast<Q::Actor*>(P);if(state.vehicle)state.vehicle=reinterpret_cast<neptune::frame_reads::Primary*>(P+0x1000);if(aim.target)aim.target=reinterpret_cast<Q::Actor*>(P);if(vehicle.node)vehicle.node=reinterpret_cast<neptune::frame_reads::Primary*>(P+0x1000);}
};
Context* current{};
std::int16_t key(void* user,std::int32_t index){auto& c=*static_cast<Context*>(user);c.events.push_back(index);return c.async[index];}
std::int16_t native_key(std::int32_t index){return key(current,index);}
}
extern "C" void retained_target_original_stage(void*,void*,unsigned*);
asm(".text\n.globl retained_target_original_stage\nretained_target_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %r8,192(%rsp)\nmov %rdx,%rbp\nlea 0x62ed1(%rcx),%r11\ncall retained_target_stage_enter\n"
    "mov 192(%rsp),%r8\nmov %eax,(%r8)\ncmp $0x63186,%eax\njne retained_target_stage_done\n"
    "movzbl 0x66a8(%rbp),%eax\nmov %eax,4(%r8)\nmovzbl -0x43(%rbp),%eax\nmov %eax,8(%r8)\nmovzbl -0x44(%rbp),%eax\nmov %eax,12(%r8)\n"
    "movzbl %dil,%eax\nmov %eax,16(%r8)\nmovzbl %r12b,%eax\nmov %eax,20(%r8)\nmovzbl %r15b,%eax\nmov %eax,24(%r8)\nretained_target_stage_done:\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "retained_target_stage_enter:\nsub $32,%rsp\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned retained_target_schema(std::uint64_t* out){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(auto& f:c->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) unsigned retained_target_probe(std::uint8_t* packet,std::int32_t* events,void* image,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.relocate();c.result.fill(0);
    c.keys.user=&c;c.keys.async_state=key;const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        auto* api=&native_key;std::memcpy(base+0x10b620,&api,8);current=&c;auto* rbp=c.locals.data()+0x100;
        std::memcpy(rbp+0x1e8,&c.vehicle.node,8);retained_target_original_stage(image,rbp,c.result.data());current=nullptr;
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::RetainedTargetContext context{c.state,c.frame,c.camera,c.menu,c.options,c.keys,c.sharing,c.peers,c.post,c.aim,c.vehicle};
        const auto d=Q::prepare_retained_target(context);c.result={static_cast<unsigned>(d.route),d.primary,d.vehicle,d.marker,d.any,d.q_edge,d.e_edge};
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);c.normalize();events[0]=static_cast<std::int32_t>(c.events.size());
    if(!c.events.empty())std::memcpy(events+1,c.events.data(),c.events.size()*4);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
