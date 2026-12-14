// Test-only adapter to the original control region and real internal wrappers.
#include "output_controls.hpp"
#include <memory>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context {
    Q::AimControllerState state{};Q::ObjectState object{};Q::ObjectViewState view{};neptune::object_names::Entry metadata{};
    Q::MotionHistory target_motion{},selected_motion{};Q::AimPredictionState prediction{};Q::FinalTargetState target{};Q::FinalControlState controls{};
    neptune::frame_reads::State frame{};neptune::frame_results::Outputs camera{};Q::ProjectionState projection{};Q::ProjectionDerived derived{};
    neptune::render_metrics::State metrics{};neptune::config::Storage options{};std::uint8_t warning{};std::uint32_t rate{},seed{};
    neptune::devices::Runtime device{};neptune::devices::Environment environment{};
    std::uint32_t driver_result{},driver_calls{},driver_argument{};std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a60e0,options.values);F(0x2e7f70,rate);F(0x2876b0,frame.time.milliseconds);F(0x28774c,frame.world.fallback_count);
        F(0x2876c0,camera.stamp);F(0x2876f0,camera.rotation);F(0x2876a8,derived.movement);
        F(0x2a7598,state.last_stamp);F(0x2a75a0,state.last_world_time);F(0x2a75a8,state.last_rotation);F(0x2a75b4,state.pending);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x7c,driver_result);F(0x80,driver_calls);F(0x84,driver_argument);
#undef F
    }
};
struct OutputContext {
    Context common;Q::OutputControlState state{};Q::AimActivationFlags flags{};
    std::uint8_t ready{},used{},used_after{};std::uint32_t route{},operation_result{},event_count{};
    std::array<std::array<std::uint32_t,3>,16> events{};
    neptune::ui::interaction::Keys keys{};std::array<std::int16_t,256> async{};
    std::array<std::int32_t,16> key_events{};std::uint32_t key_count{};
    alignas(16) std::array<std::uint8_t,0x6900> locals{};
    void schema(){common.schema();
#define F(r,v) common.fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6559,common.object.previous_config);F(0x2a66c1,common.object.current_results);F(0x2a66c0,ready);
        F(0x2a7581,common.target.vehicle_selected);F(0x2a7626,flags.trigger_active);F(0x2a7627,flags.trigger_latched);
        F(0x2a7645,flags.fire_active);F(0x2a7646,flags.fire_latched);F(0x2a7647,flags.fire_suppressed);
        F(0x2a7644,state.delayed);F(0x2a7648,state.delayed_since);F(0x2ca4e9,state.fire_down);
        F(0x2ca4ea,state.sequence_right_down);F(0x2ca4eb,state.sequence_left_down);F(0x2ca4ec,state.sequence_left_up);F(0x2ca4ed,state.sequence_right_up);
        F(0x2ca4f0,state.changed_at);F(0x2ca4f8,state.interval);F(0x5ea9e0,common.seed);
        F(0x5eafd0,keys.samples);F(0x5eb0d0,keys.stable);
#undef F
#define F(r,v) common.fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x100,used);F(0x101,used_after);F(0x104,route);F(0x108,operation_result);F(0x10c,event_count);F(0x110,events);
        F(0x200,key_count);F(0x204,key_events);F(0x300,async);
#undef F
    }
};
thread_local OutputContext* active;
std::int32_t native_driver(std::uint8_t wait){auto& e=*active;++e.common.driver_calls;e.common.driver_argument=wait;e.events[e.event_count++]={0,wait,0};return static_cast<std::int32_t>(e.common.driver_result);}
std::int32_t candidate_driver(void*,std::uint8_t wait){return native_driver(wait);}
std::int32_t native_c8(std::uint8_t value){auto& e=*active;e.events[e.event_count++]={1,value,0};return static_cast<std::int32_t>(e.operation_result);}
std::int32_t native_d0(std::uint8_t value){auto& e=*active;e.events[e.event_count++]={2,value,0};return static_cast<std::int32_t>(e.operation_result);}
std::int32_t native_move(std::uint16_t x,std::uint16_t y){auto& e=*active;e.events[e.event_count++]={3,x,y};return static_cast<std::int32_t>(e.operation_result);}
std::int32_t candidate_c8(void*,std::uint8_t value){return native_c8(value);}
std::int32_t candidate_d0(void*,std::uint8_t value){return native_d0(value);}
std::int32_t candidate_move(void*,std::uint16_t x,std::uint16_t y){return native_move(x,y);}
std::int16_t native_key(std::int32_t index){auto& e=*active;e.key_events[e.key_count++]=index;return e.async[index];}
std::int16_t candidate_key(void*,std::int32_t index){return native_key(index);}
}
extern "C" unsigned output_controls_original(void*,void*);
asm(".text\n.globl output_controls_original\noutput_controls_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nxor %r11d,%r11d\nmov $1,%esi\nmovzbl 0x6690(%rbp),%r12d\nmovss -0x7c(%rbp),%xmm8\nlea 0x66dd4(%rcx),%rax\ncall output_controls_enter\nmov %r12b,0x6691(%rbp)\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "output_controls_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned output_controls_schema(std::uint64_t* out){auto e=std::make_unique<OutputContext>();e->schema();unsigned i=0,offset=0;for(auto& f:e->common.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(e->common.fields.size());}
extern "C" __declspec(dllexport) unsigned output_controls_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto storage=std::make_unique<OutputContext>();auto& e=*storage;e.schema();auto& c=e.common;std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}active=&e;
    c.device.driver.check=&candidate_driver;c.device.driver.move=&candidate_move;
    c.device.driver.operation_c8=&candidate_c8;c.device.driver.operation_d0=&candidate_d0;e.keys.async_state=&candidate_key;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto set=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};
        set(0x28dcb8,&native_driver);set(0x28dcc0,&native_move);set(0x28dcc8,&native_c8);set(0x28dcd0,&native_d0);set(0x10b620,&native_key);
        auto* rbp=e.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(-0x7c,1.f);put(0x6690,e.used);e.route=output_controls_original(image,rbp);e.used_after=rbp[0x6691];
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::AimControllerContext controller{c.state,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::OutputControlContext context{e.state,e.flags,controller,e.ready,e.keys};
        e.route=static_cast<std::uint32_t>(Q::output_controls(e.used,context));e.used_after=1;
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);active=nullptr;
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
