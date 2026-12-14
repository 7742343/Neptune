// Test-only adapter for the uninterrupted original 62ED1..63E40 segment.
#include "retained_landing.hpp"
#include <memory>
#include <bit>
#include <string_view>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace G=Q::geometry;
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
    std::uint32_t language{},route{},draw_size{};std::array<char16_t,64> label{};std::array<std::uint8_t,8192> draw{};
    std::vector<Field> fields;alignas(16) std::array<std::uint8_t,0x6900> locals{};
    Q::LandingCandidates landing{};Q::LandingSolution solution{};Q::LandingChart chart{};Q::LandingLabels labels{};
    Q::LandingControlState landing_control{};Q::AimControllerState controller{};
    Q::ObjectState object{};Q::ObjectViewState view{};neptune::object_names::Entry metadata{};
    Q::MotionHistory target_motion{},selected_motion{};Q::AimPredictionState prediction{};Q::FinalTargetState final_target{};Q::FinalControlState controls{};
    Q::ProjectionDerived derived{};std::uint8_t warning{},used{};std::uint32_t rate{},random_seed{},font_mode{},geometry_flags{};
    Q::LandingPoint geometry_origin{};float score{};
    neptune::devices::Runtime device{};neptune::devices::Environment environment{};
    std::uint32_t driver_result{},driver_calls{},driver_argument{},operations{};std::array<std::uint16_t,16> operation_arguments{};
    std::array<neptune::font::FontGroup,512> groups{};std::array<neptune::font::GlyphSlot,4096> glyphs{};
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

        F(0x2c8830,landing.points);F(0x2c8cf0,landing.valid);F(0x2c8d60,landing.collided);
        F(0x2c8dd0,landing.pitch);F(0x2c8f70,landing.yaw);F(0x2c9110,landing.time);F(0x2c92b0,landing.weight);
        F(0x2c9450,landing.landing);F(0x2c9910,landing.distance);F(0x2c9ab0,landing.occluded);F(0x2c9b20,landing.viable);
        F(0x2c9b88,landing.solution);F(0x2c9b94,landing.selected);F(0x2c9ba0,landing.body);F(0x2c9c60,landing.viable_count);F(0x2c9c64,landing.coverage);

        F(0x2c8824,solution);F(0x2c9c68,chart.extent);F(0x2c9c70,chart.center);F(0x2c9c78,chart.text);
        F(0x2c9c80,chart.line_step);F(0x2c9c84,chart.point_radius);F(0x2c9c88,chart.rings);F(0x2c9ca0,chart.points);F(0x2c9fd0,labels);
        F(0x2ca4d0,landing_control.last_stamp);F(0x2ca4d8,landing_control.last_milliseconds);F(0x2ca4e0,landing_control.stalled);F(0x2ca4e4,landing_control.last_error);F(0x2ca4e8,landing_control.inverted);
        F(0x2a6798,frame.selection.result);F(0x2e7f70,rate);F(0x2876b0,frame.time.milliseconds);F(0x28774c,frame.world.fallback_count);
        F(0x2876c0,camera.stamp);F(0x2876f0,camera.rotation);F(0x2876a8,derived.movement);
        F(0x2a7598,controller.last_stamp);F(0x2a75a0,controller.last_world_time);F(0x2a75a8,controller.last_rotation);F(0x2a75b4,controller.pending);
        F(0x2a542e,frame.selection.phase);F(0x2a542f,frame.selection.ready);F(0x28eff4,language);
#undef F
        for(unsigned i=0;i<16;++i)fields.push_back({P+i*0x1000,sizeof(Q::Actor),&actors[i]});
        for(unsigned i=0;i<8;++i)fields.push_back({P+0x10000+i*0x1000,sizeof(neptune::frame_reads::Primary),&vehicles[i]});
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x20000,parameters);F(0x20030,vehicle.node);F(0x20038,vehicle.horizontal_error);F(0x21000,async);
        F(0x25000,score);F(0x25004,used);F(0x25008,font_mode);F(0x2500c,geometry_flags);F(0x25010,geometry_origin);
        F(0x25020,driver_result);F(0x25024,driver_calls);F(0x25028,driver_argument);F(0x2502c,operations);F(0x25030,operation_arguments);
        F(0x22000,result.point);F(0x2200c,result.preview_kind);F(0x22010,route);F(0x22014,draw_size);F(0x22018,label);F(0x23000,draw);
#undef F
    }
    void prepare_font(){
        if(!font_mode)return;
        const auto size=metrics.line_heights[3];const auto bits=std::bit_cast<std::uint32_t>(size);
        auto& group=groups[(bits^(bits>>16))&511];group.size=size;group.occupied=1;group.glyphs=glyphs.data();group.vertical.ascender=size+.25f;
        const auto put=[&](char16_t cp){auto index=unsigned(cp)&4095u;while(glyphs[index].occupied){if(glyphs[index].codepoint==cp)return;index=(index+1)&4095u;}
            auto& slot=glyphs[index];slot.codepoint=cp;slot.occupied=1;slot.ready=font_mode!=2||cp%7!=0;
            slot.metrics.advance=static_cast<float>(cp%9+3);slot.metrics.bearing=static_cast<float>(cp%3)-.5f;};
        for(char16_t cp=32;cp<127;++cp)if(font_mode!=2||cp%5!=0)put(cp);
        for(const auto cp:std::u16string_view(u"命中率刻度时间●角度就位开火爆炸被障碍遮挡落点偏离全部方向无法切换目标"))put(cp);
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
std::int32_t native_driver(std::uint8_t wait){++current->driver_calls;current->driver_argument=wait;return static_cast<std::int32_t>(current->driver_result);}
std::int32_t candidate_driver(void*,std::uint8_t wait){return native_driver(wait);}
std::int32_t native_operation(std::uint16_t value){current->operation_arguments[current->operations++]=value;return 0;}
std::int32_t candidate_operation(void*,std::uint16_t value){return native_operation(value);}
}
extern "C" unsigned retained_landing_original(void*,void*);
asm(".text\n.globl retained_landing_original\nretained_landing_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nlea 0x62ed1(%rcx),%rax\ncall retained_landing_enter\n"
    "movzbl %r12b,%eax\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "retained_landing_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned retained_landing_schema(std::uint64_t* out){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(auto& f:c->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) unsigned retained_landing_probe(std::uint8_t* packet,std::int32_t* events,void* image,void* scene0,void* scene1,
    G::Intersect intersect,G::GeometryTransform transform,G::Occluded query,G::OccludedPacket four,G::OccludedPacket eight,G::OccludedPacket sixteen,unsigned csr,unsigned capacity){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.relocate(false);
    c.held={};c.result={};c.unraised={};c.keys.user=&c;c.keys.async_state=key;const char16_t* label=u"[initial]";c.label.fill(0);
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    c.prepare_font();current=&c;c.device.driver.check=&candidate_driver;c.device.driver.operation_e0=&candidate_operation;
    G::Publication publication{};publication.enabled=(c.geometry_flags&1)!=0;publication.ready=(c.geometry_flags&4)!=0;publication.origin=c.geometry_origin;
    const std::uint8_t valid=(c.geometry_flags&2)!=0;G::ScenePair scenes{};scenes.scenes={scene0,scene1};
    const G::OcclusionApi api{query,four,eight,sixteen};G::OcclusionContext occlusion{publication,valid,scenes,api};G::HitContext hit{publication,valid,scenes,intersect,transform};
    neptune::font::FontCache fonts{c.groups.data(),nullptr,nullptr,{},nullptr};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto set=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};
        set(0x2a6e98,c.frame.primary);set(0x2a6fd8,c.table.buckets);auto* api=&native_key;set(0x10b620,api);current=&c;
        set(0x28dcb8,&native_driver);set(0x28dce0,&native_operation);set(0x2e7f30,c.groups.data());base[0x2e8200]=0;
        set(0x2a49c0,publication.enabled);set(0x2a49c1,valid);set(0x2a49c2,publication.ready);set(0x2a49e0,publication.origin);
        set(0x2876a0,c.parameters.drawing.screen_center);set(0x2a75c0,label);set(0x2e7f80,writer.cursor);set(0x2e7f88,writer.end);auto* cursor=base+0x2e7f80;set(0x2e7f90,cursor);
        auto* rbp=c.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(0x1e8,c.vehicle.node);put(0xe4,c.vehicle.horizontal_error);put(0x60,c.parameters.limit);put(0x11c,c.parameters.minimum_distance);put(0x14c,c.parameters.screen_fraction);
        put(0x70,c.parameters.drawing.elevation);put(-0x60,c.parameters.drawing.stroke);put(0x268,c.parameters.drawing.text_gap);put(-0x40,c.result.point);put(0x6698,c.result.preview_kind);
        const std::array<unsigned,4> mask{0x7fffffff,0x7fffffff,0x7fffffff,0x7fffffff};put(0x80,mask);
        put(0x18,500.f);put(-8,.25f);put(-0x58,.5f);put(-0x7c,1.f);put(-0x48,std::bit_cast<float>(0x3c8efa35u));
        put(0xb8,10.f);put(0x1ac,150.f);put(0x148,200.f);put(0xa8,0.f);put(0xa0,std::bit_cast<float>(0x40c90fdbu));
        put(0x74,c.score);put(-0x18,.8f);put(0x118,.35f);put(0x6c,1.5f);put(-0x28,.6f);put(-0x74,2.f);
        put(-0x80,100.f);put(0x64,.3f);put(-0x20,8.f);put(0x98,5.f);put(0x68,20.f);put(0x6690,c.used);
        put(-0x70,std::array<std::uint32_t,4>{0x80000000,0x80000000,0x80000000,0x80000000});
        c.used=static_cast<std::uint8_t>(retained_landing_original(image,rbp));std::memcpy(&c.score,rbp+0x74,4);std::memcpy(c.result.point.data(),rbp-0x40,12);std::memcpy(&c.result.preview_kind,rbp+0x6698,1);
        c.route=c.result.preview_kind>=0;
        std::memcpy(&writer.cursor,base+0x2e7f80,8);std::memcpy(&label,base+0x2a75c0,8);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::RetainedTargetContext shared{c.target,c.frame,c.camera,c.menu,c.options,c.keys,c.sharing,c.peers,c.post,c.aim,c.vehicle};
        Q::RetainedCycleContext cycling{shared,c.selected,c.projection,c.metrics,c.table,c.state};
        Q::AimProjectionContext projection{c.camera,c.projection,c.derived,c.metrics};
        Q::RetainedDrawState state{label};Q::RetainedDrawContext drawing{state,c.frame.selection,c.language,projection,writer};
        Q::LandingFlowContext flow{c.landing,c.solution,c.chart,c.labels,c.frame.selection,c.target.kind,c.options.values[0xba],c.language,state.label,projection,fonts,writer,hit,occlusion};
        Q::AimControllerContext controller{c.controller,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.final_target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.random_seed,c.device,c.environment};
        Q::LandingControlContext control{c.landing_control,controller,c.frame.selection,c.keys};
        const auto result=Q::retained_landing(cycling,c.actor_draw,c.parameters,drawing,flow,control,c.score,c.used);
        c.result=result.target;c.route=result.trajectory;label=state.label;
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);current=nullptr;c.draw_size=static_cast<std::uint32_t>(writer.cursor-c.draw.data());
    for(unsigned i=0;i+1<c.label.size()&&label[i];++i)c.label[i]=label[i];
    c.relocate(true);offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}
    events[0]=static_cast<std::int32_t>(c.events.size());if(!c.events.empty())std::memcpy(events+1,c.events.data(),c.events.size()*4);return after;
}
