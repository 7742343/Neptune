// Test-only original-stage CPU adapter. No original image in production.
#include "aim_activation.hpp"
#include <memory>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace G=Q::geometry;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    Q::AimControllerState controller{};Q::ObjectState object{};Q::ObjectViewState view{};neptune::object_names::Entry metadata{};
    Q::MotionHistory target_motion{},selected_motion{};Q::AimPredictionState prediction{};Q::FinalTargetState target{};Q::FinalControlState controls{};
    neptune::frame_reads::State frame{};neptune::frame_results::Outputs camera{};Q::ProjectionState projection{};Q::ProjectionDerived derived{};
    neptune::render_metrics::State metrics{};neptune::config::Storage options{};std::uint8_t warning{};std::uint32_t rate{},seed{};
    neptune::devices::Runtime device{};neptune::devices::Environment environment{};
    Q::AimActivationFlags flags{};Q::AimActivationState state{};Q::AimActivationFrame local{};Q::AimSmoothingState smoothing{};
    Q::ActorAimState aim{};Q::BoneState bones{};Q::VehiclePartCandidate vehicle{};Q::ProjectileCandidate projectile{};Q::Actor actor{};
    std::uint8_t selected_valid{},enabled{},menu{};neptune::ui::interaction::Keys keys{};std::array<std::int16_t,256> async{};
    G::Publication publication{};std::uint8_t world_valid{};G::ScenePair scenes{};
    std::uint32_t held{},driver_result{},driver_calls{},driver_argument{},key_count{},draw_size{},capacity{};
    std::array<std::int32_t,64> key_events{};std::array<std::uint8_t,256> draw{};
    std::vector<Field> fields;alignas(16)std::array<std::uint8_t,0x6900> locals{};
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6559,object.previous_config);F(0x2a66c1,object.current_results);F(0x2a6764,view.smoothed_height);
        F(0x2877a8,target_motion.velocity);F(0x28a9e8,selected_motion.velocity);F(0x2a7584,prediction.vertical_compensation);
        F(0x2a7580,target.auxiliary);F(0x2a7581,target.vehicle_selected);F(0x2a7582,target.forced_actor);F(0x2a7588,target.position);F(0x2a7594,target.distance);F(0x20ad54,target.selected_bone);
        F(0x2a75bc,controls.smoothing);F(0x2a7583,controls.auto_fire);F(0x2c3f98,controls.distance_limit);F(0x2a60e0,options.values);F(0x287682,warning);F(0x2e7f70,rate);F(0x5ea9e0,seed);
        F(0x2876b0,frame.time.milliseconds);F(0x28774c,frame.world.fallback_count);F(0x2876c0,camera.stamp);F(0x2876e0,camera.position);F(0x2876f0,camera.rotation);F(0x28769d,camera.detail_enabled);
        F(0x2876ec,projection.x_scale);F(0x2876fc,projection.y_scale);F(0x287700,projection.matrix);F(0x2876a8,derived.movement);F(0x287760,derived.basis[2]);F(0x2e8e68,metrics);
        F(0x2a7598,controller.last_stamp);F(0x2a75a0,controller.last_world_time);F(0x2a75a8,controller.last_rotation);F(0x2a75b4,controller.pending);
        F(0x2a78a8,controller.circle);F(0x2a78c8,controller.offset);F(0x2a78f0,controller.speed);
        F(0x2a75d6,flags.vehicle_retained);F(0x2a7626,flags.trigger_active);F(0x2a7627,flags.trigger_latched);F(0x2a7645,flags.fire_active);F(0x2a7646,flags.fire_latched);F(0x2a7647,flags.fire_suppressed);
        F(0x2c3fa0,state.original_position);F(0x2c3fb0,smoothing.transition_ticks);F(0x2c3fb8,state.outside_ticks);F(0x2c3fc0,state.ramp_ticks);F(0x2c3fc8,state.ramp_held);F(0x2c3fd0,state.fire_ticks);
        F(0x2a6fe8,aim.target);F(0x2a75d7,aim.retained);F(0x2a7624,aim.retained_horizontal);F(0x2a7628,bones.projected);F(0x2c3e94,selected_valid);F(0x20ad58,enabled);F(0x2e8204,menu);
        F(0x5eafd0,keys.samples);F(0x5eb0d0,keys.stable);F(0x2a49e0,publication.origin);F(0x2a49c0,publication.enabled);F(0x2a49c1,world_valid);F(0x2a49c2,publication.ready);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,metadata);F(0x40,held);F(0x44,vehicle.address);F(0x50,projectile.node);
        F(0x60,local.controller_used);F(0x61,local.aim_active);F(0x62,local.trigger_path);F(0x64,local.projected);F(0x70,local.movement);F(0x78,local.offsets);F(0x80,local.marker_color);
        F(0x84,driver_result);F(0x88,driver_calls);F(0x8c,driver_argument);F(0x90,key_count);F(0x94,key_events);F(0x194,draw_size);F(0x198,capacity);F(0x200,async);F(0x400,draw);F(0x2000,actor);
#undef F
    }
};
thread_local Context* active;
std::int32_t native_driver(std::uint8_t wait){++active->driver_calls;active->driver_argument=wait;return static_cast<std::int32_t>(active->driver_result);}
std::int32_t candidate_driver(void*,std::uint8_t wait){return native_driver(wait);}
std::int16_t native_key(std::int32_t index){active->key_events[active->key_count++]=index;return active->async[index];}
std::int16_t candidate_key(void*,std::int32_t index){return native_key(index);}
}
extern "C" unsigned aim_activation_original_stage(void*,void*,unsigned*);
asm(".text\n.globl aim_activation_original_stage\naim_activation_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nmov (%r8),%edi\nxor %r15d,%r15d\nmov $1,%r13d\nlea 0x2a7588(%rcx),%r12\nlea 0x5e3e6(%rcx),%r11\ncall aim_activation_stage_enter\nmovzbl %r14b,%eax\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "aim_activation_stage_enter:\nsub $64,%rsp\nxorps %xmm10,%xmm10\nmov 0xd8(%rbp),%rsi\nmovzbl 0x66b0(%rbp),%r14d\nmovss 8(%r12),%xmm9\n"
    "movss -0x80(%rbp),%xmm14\nmovss 0x18(%rbp),%xmm11\nmovss 0x1c(%rbp),%xmm12\nmovss 0x2c(%rbp),%xmm13\nmovss -0x28(%rbp),%xmm15\nmovss 0x34(%rbp),%xmm8\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned aim_activation_schema(std::uint64_t* out){auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned aim_activation_probe(std::uint8_t* packet,void* image,void* first,void* second,void* const* functions,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}active=&c;
    if(c.aim.target)c.aim.target=&c.actor;
    c.device.driver.check=&candidate_driver;c.keys.async_state=&candidate_key;c.scenes.scenes={first,second};
    const G::OcclusionApi api{reinterpret_cast<G::Occluded>(functions[0]),reinterpret_cast<G::OccludedPacket>(functions[1]),reinterpret_cast<G::OccludedPacket>(functions[2]),reinterpret_cast<G::OccludedPacket>(functions[3])};
    G::OcclusionContext geometry{c.publication,c.world_valid,c.scenes,api};
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.capacity,nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto put=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};
        put(0x2a7578,&c.metadata);put(0x28dcb8,&native_driver);put(0x10b620,&native_key);put(0x2e7f80,writer.cursor);put(0x2e7f88,writer.end);put(0x2e7f90,base+0x2e7f80);
        auto* rbp=c.locals.data()+0x100;const auto local=[&](std::ptrdiff_t at,const auto& value){std::memcpy(rbp+at,&value,sizeof(value));};
        local(-0x80,100.f);local(-0x7c,1.f);local(-0x78,3.f);local(-0x20,8.f);local(-0xc,15.f);local(-0x10,4.f);local(-8,.25f);local(-0x18,.8f);local(-0x54,.2f);
        local(0x30,.7f);local(0x64,.3f);local(0xe8,.1f);local(0x148,200.f);local(0x18,500.f);local(0x1c,.75f);local(0x2c,25.f);local(-0x28,.6f);local(0x34,60.f);
        local(0xd8,c.vehicle.address);local(0x10,c.projectile.node);local(0x66b0,c.local.controller_used);local(0x66a0,c.local.aim_active);local(-0x14,c.local.trigger_path);
        local(0x20,c.local.projected);local(0x66a8,c.local.movement);local(0x6698,c.local.offsets);local(0x1b0,c.local.marker_color);
        c.local.controller_used=static_cast<std::uint8_t>(aim_activation_original_stage(image,rbp,&c.held));
        const auto take=[&](std::ptrdiff_t at,auto& value){std::memcpy(&value,rbp+at,sizeof(value));};
        take(0x66a0,c.local.aim_active);take(-0x14,c.local.trigger_path);take(0x20,c.local.projected);take(0x66a8,c.local.movement);take(0x6698,c.local.offsets);take(0x1b0,c.local.marker_color);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        Q::AimControllerContext controller{c.controller,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::AimActivationContext context{c.flags,c.state,c.local,c.smoothing,controller,c.aim,c.bones,c.vehicle,c.projectile,c.selected_valid,c.enabled,c.menu,c.keys,geometry,writer};
        Q::activate_aim(context,c.held!=0);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);active=nullptr;c.draw_size=static_cast<unsigned>(writer.cursor-c.draw.data());if(c.aim.target)c.aim.target=reinterpret_cast<Q::Actor*>(P+0x2000);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
