// Test-only native635B2..63BE0 adapter, including original3353C/72C84/7DB4.
#include "retained_cycle.hpp"
#include <memory>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    Q::RetainedTargetState target{};neptune::frame_reads::State frame{};
    neptune::frame_results::Outputs camera{};std::array<float,3> camera_position{};
    std::uint8_t menu{};neptune::config::Storage options{};neptune::ui::interaction::Keys keys{};
    neptune::position_sharing::State sharing{};neptune::web_radar_producer::PeerView peers{};
    Q::PostPrimaryState post{};Q::ActorAimState aim{};Q::VehicleCandidate vehicle{};
    Q::RetainedCycleState state{};Q::SelectedProjectionState selected{};Q::ProjectionState projection{};neptune::render_metrics::State metrics{};
    std::array<Q::Actor,64> actors{};std::array<neptune::frame_reads::Primary,8> vehicles{};
    std::array<neptune::frame_reads::Primary*,8> vehicle_table{};neptune::business::ActorTable table{actors.data()};
    Q::RetainedTargetDecision decision{};Q::RetainedTargetPosition result{};
    float minimum_distance{},screen_fraction{};std::vector<Field> fields;
    alignas(16) std::array<std::uint8_t,0x6900> locals{};
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x20adb0,target.kind);F(0x2c77f8,target.actor);F(0x2c7800,target.vehicle);F(0x2c7808,target.peer_position);F(0x2c7814,target.peer_index);
        F(0x2c3e20,post.marker.position);F(0x2c3e30,post.marker.valid);F(0x2c1710,peers.points);F(0x2c1df0,peers.count);
        F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);F(0x2a6e68,frame.primary_count);
        F(0x2c7820,state.entries);F(0x2c8820,state.count);F(0x2a7aa8,selected.position);
        F(0x2876e0,camera_position);F(0x2876ec,projection.x_scale);F(0x2876fc,projection.y_scale);F(0x287700,projection.matrix);F(0x2e8e68,metrics);
#undef F
        for(unsigned i=0;i<16;++i)fields.push_back({P+i*0x1000,sizeof(Q::Actor),&actors[i]});
        for(unsigned i=0;i<8;++i)fields.push_back({P+0x10000+i*0x1000,sizeof(neptune::frame_reads::Primary),&vehicles[i]});
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x20000,decision);F(0x20010,minimum_distance);F(0x20014,screen_fraction);F(0x20020,result.point);F(0x2002c,result.preview_kind);
#undef F
    }
    std::uint64_t decode(std::uint64_t p){
        if(p>=P&&p<P+0x10000&&(p-P)%0x1000==0)return reinterpret_cast<std::uint64_t>(&actors[(p-P)/0x1000]);
        if(p>=P+0x10000&&p<P+0x18000&&(p-P)%0x1000==0)return reinterpret_cast<std::uint64_t>(&vehicles[(p-P-0x10000)/0x1000]);
        return p;
    }
    std::uint64_t encode(std::uint64_t p){
        for(unsigned i=0;i<16;++i)if(p==reinterpret_cast<std::uint64_t>(&actors[i]))return P+i*0x1000;
        for(unsigned i=0;i<8;++i)if(p==reinterpret_cast<std::uint64_t>(&vehicles[i]))return P+0x10000+i*0x1000;
        return p;
    }
    void relocate(bool reverse){
        const auto convert=[&](auto& pointer){auto n=reinterpret_cast<std::uint64_t>(pointer);n=reverse?encode(n):decode(n);std::memcpy(&pointer,&n,8);};
        convert(target.actor);convert(target.vehicle);for(auto& actor:actors)convert(actor.next);
        for(auto& e:state.entries)if(e.kind==0||e.kind==1){std::uint64_t v;std::memcpy(&v,e.link.data(),8);v=reverse?encode(v):decode(v);std::memcpy(e.link.data(),&v,8);}
        if(!reverse){for(unsigned i=0;i<8;++i)vehicle_table[i]=&vehicles[i];frame.primary=vehicle_table.data();std::memcpy(camera.position.data(),camera_position.data(),12);}
    }
};
}
extern "C" void retained_cycle_original_stage(void*,void*);
asm(".text\n.globl retained_cycle_original_stage\nretained_cycle_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nmovzbl 0x20adb0(%rcx),%r8d\nmovzbl 0x66a8(%rbp),%r9d\nmovzbl -0x43(%rbp),%esi\nmovzbl -0x44(%rbp),%r13d\nmovzbl 0x669a(%rbp),%r12d\nmovzbl 0x669b(%rbp),%r15d\nmovzbl 0x6698(%rbp),%r14d\nxor %r11d,%r11d\nxorps %xmm10,%xmm10\nmovss -0x78(%rbp),%xmm9\nmovss -0x5c(%rbp),%xmm11\nmovss 0x16f1e8(%rcx),%xmm15\nlea 0x635b2(%rcx),%rax\ncall retained_cycle_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "retained_cycle_stage_enter:\nsub $32,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned retained_cycle_schema(std::uint64_t* out){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(auto& f:c->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) unsigned retained_cycle_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.relocate(false);const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        std::memcpy(base+0x2a6e98,&c.frame.primary,8);std::memcpy(base+0x2a6fd8,&c.table.buckets,8);
        auto* rbp=c.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(0x11c,c.minimum_distance);put(0x14c,c.screen_fraction);put(0x66a8,c.decision.primary);put(-0x43,c.decision.vehicle);put(-0x44,c.decision.marker);
        put(0x669a,c.decision.q_edge);put(0x669b,c.decision.e_edge);put(0x6698,c.result.preview_kind);put(-0x40,c.result.point);put(-0x78,c.selected.position[0]);put(-0x5c,c.selected.position[1]);
        const std::array<unsigned,4> mask{0x7fffffff,0x7fffffff,0x7fffffff,0x7fffffff};put(0x80,mask);
        retained_cycle_original_stage(image,rbp);std::memcpy(c.result.point.data(),rbp-0x40,12);std::memcpy(&c.result.preview_kind,rbp+0x6698,1);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::RetainedTargetContext shared{c.target,c.frame,c.camera,c.menu,c.options,c.keys,c.sharing,c.peers,c.post,c.aim,c.vehicle};
        Q::RetainedCycleContext context{shared,c.selected,c.projection,c.metrics,c.table,c.state};
        Q::cycle_retained_target(context,c.decision,c.result,c.minimum_distance,c.screen_fraction);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);c.relocate(true);offset=0;
    for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
