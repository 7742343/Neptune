// Test-only adapter for the uninterrupted original 62ED1..63E40 segment.
#include "retained_stage.hpp"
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
    Q::PostPrimaryState post{};Q::ActorAimState aim{};Q::VehicleCandidate vehicle{};Q::ActorDrawState actor_draw{};
    Q::RetainedCycleState state{};Q::SelectedProjectionState selected{};Q::ProjectionState projection{};neptune::render_metrics::State metrics{};
    std::array<Q::Actor,64> actors{};std::array<neptune::frame_reads::Primary,8> vehicles{};
    std::array<neptune::frame_reads::Primary*,8> vehicle_table{};neptune::business::ActorTable table{actors.data()};
    Q::RetainedStageParameters parameters{};Q::RetainedTargetPosition result{};std::array<float,3> unraised{};
    std::array<std::uint8_t,3> held{}; //live control inputs, only defined on trajectory route
    std::array<std::int16_t,256> async{};std::vector<std::int32_t> events;
    std::uint32_t language{},route{},draw_size{};std::array<char16_t,32> label{};std::array<std::uint8_t,4096> draw{};
    std::vector<Field> fields;alignas(16) std::array<std::uint8_t,0x6900> locals{};
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x20adb0,target.kind);F(0x2c77f8,target.actor);F(0x2c7800,target.vehicle);F(0x2c7808,target.peer_position);F(0x2c7814,target.peer_index);
        F(0x2c7815,target.previous_q);F(0x2c7816,target.previous_e);
        F(0x291b97,frame.chains.blocked);F(0x2a542d,frame.selection.scheduled);F(0x28769d,camera.detail_enabled);F(0x2e8204,menu);
        F(0x2a60e0,options.values);F(0x5eafd0,keys.samples);F(0x5eb0d0,keys.stable);F(0x296840,sharing.reserved_0000);
        F(0x2c3e08,post.peer.position);F(0x2c3e14,post.peer.horizontal_error);F(0x2c3e18,post.peer.index);F(0x2c3e19,post.peer.valid);
        F(0x2c3e20,post.marker.position);F(0x2c3e2c,post.marker.horizontal_error);F(0x2c3e30,post.marker.valid);
        F(0x2a6fe8,aim.target);F(0x2c3e34,actor_draw.score);F(0x2c1710,peers.points);F(0x2c1df0,peers.count);
        F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);F(0x2a6e68,frame.primary_count);
        F(0x2c7820,state.entries);F(0x2c8820,state.count);F(0x2a7aa8,selected.position);
        F(0x2876e0,camera_position);F(0x2876ec,projection.x_scale);F(0x2876fc,projection.y_scale);F(0x287700,projection.matrix);F(0x2e8e68,metrics);
        F(0x2a542e,frame.selection.phase);F(0x2a542f,frame.selection.ready);F(0x28eff4,language);
#undef F
        for(unsigned i=0;i<16;++i)fields.push_back({P+i*0x1000,sizeof(Q::Actor),&actors[i]});
        for(unsigned i=0;i<8;++i)fields.push_back({P+0x10000+i*0x1000,sizeof(neptune::frame_reads::Primary),&vehicles[i]});
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x20000,parameters);F(0x20030,vehicle.node);F(0x20038,vehicle.horizontal_error);F(0x21000,async);
        F(0x22000,result.point);F(0x2200c,result.preview_kind);F(0x22010,route);F(0x22014,draw_size);F(0x22018,label);F(0x23000,draw);F(0x24000,unraised);F(0x24010,held);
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
        convert(target.actor);convert(target.vehicle);convert(aim.target);convert(vehicle.node);for(auto& actor:actors)convert(actor.next);
        for(auto& e:state.entries)if(e.kind==0||e.kind==1){std::uint64_t v;std::memcpy(&v,e.link.data(),8);v=reverse?encode(v):decode(v);std::memcpy(e.link.data(),&v,8);}
        if(!reverse){for(unsigned i=0;i<8;++i)vehicle_table[i]=&vehicles[i];frame.primary=vehicle_table.data();std::memcpy(camera.position.data(),camera_position.data(),12);}
    }
};
Context* current{};
std::int16_t key(void* user,std::int32_t i){auto& c=*static_cast<Context*>(user);c.events.push_back(i);return c.async[i];}
std::int16_t native_key(std::int32_t i){return key(current,i);}
}
extern "C" unsigned retained_stage_original(void*,void*);
asm(".text\n.globl retained_stage_original\nretained_stage_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nlea 0x62ed1(%rcx),%rax\ncall retained_stage_enter\n"
    "movss %xmm13,0x6780(%rbp)\nmovss %xmm14,0x6784(%rbp)\nmovss %xmm12,0x6788(%rbp)\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "retained_stage_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned retained_stage_schema(std::uint64_t* out){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(auto& f:c->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) unsigned retained_stage_probe(std::uint8_t* packet,std::int32_t* events,void* image,unsigned csr,unsigned capacity){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.relocate(false);
    c.held={};c.result={};c.unraised={};c.keys.user=&c;c.keys.async_state=key;const char16_t* label=u"[initial]";c.label.fill(0);
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto set=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};
        set(0x2a6e98,c.frame.primary);set(0x2a6fd8,c.table.buckets);auto* api=&native_key;set(0x10b620,api);current=&c;
        set(0x2876a0,c.parameters.drawing.screen_center);set(0x2a75c0,label);set(0x2e7f80,writer.cursor);set(0x2e7f88,writer.end);auto* cursor=base+0x2e7f80;set(0x2e7f90,cursor);
        auto* rbp=c.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(0x1e8,c.vehicle.node);put(0xe4,c.vehicle.horizontal_error);put(0x60,c.parameters.limit);put(0x11c,c.parameters.minimum_distance);put(0x14c,c.parameters.screen_fraction);
        put(0x70,c.parameters.drawing.elevation);put(-0x60,c.parameters.drawing.stroke);put(0x268,c.parameters.drawing.text_gap);put(-0x40,c.result.point);put(0x6698,c.result.preview_kind);
        const std::array<unsigned,4> mask{0x7fffffff,0x7fffffff,0x7fffffff,0x7fffffff};put(0x80,mask);
        c.route=retained_stage_original(image,rbp);current=nullptr;std::memcpy(c.result.point.data(),rbp-0x40,12);std::memcpy(&c.result.preview_kind,rbp+0x6698,1);
        if(c.route){std::memcpy(c.unraised.data(),rbp+0x6780,12);
            c.held={rbp[0x66a8],rbp[-0x43],rbp[-0x44]};}
        std::memcpy(&writer.cursor,base+0x2e7f80,8);std::memcpy(&label,base+0x2a75c0,8);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::RetainedTargetContext shared{c.target,c.frame,c.camera,c.menu,c.options,c.keys,c.sharing,c.peers,c.post,c.aim,c.vehicle};
        Q::RetainedCycleContext cycling{shared,c.selected,c.projection,c.metrics,c.table,c.state};
        Q::ProjectionDerived derived{};Q::AimProjectionContext projection{c.camera,c.projection,derived,c.metrics};
        Q::RetainedDrawState state{label};Q::RetainedDrawContext drawing{state,c.frame.selection,c.language,projection,writer};
        const auto result=Q::retained_stage(cycling,c.actor_draw,c.parameters,drawing);c.result=result.target;c.unraised=result.unraised_point;c.route=result.trajectory;label=state.label;
        if(result.trajectory)c.held={result.held.primary,result.held.vehicle,result.held.marker};
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);c.draw_size=static_cast<std::uint32_t>(writer.cursor-c.draw.data());
    for(unsigned i=0;i+1<c.label.size()&&label[i];++i)c.label[i]=label[i];
    c.relocate(true);offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}
    events[0]=static_cast<std::int32_t>(c.events.size());if(!c.events.empty())std::memcpy(events+1,c.events.data(),c.events.size()*4);return after;
}
