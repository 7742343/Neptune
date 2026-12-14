// Test-only adapter to the original control region and real internal wrappers.
#include "landing_control.hpp"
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
thread_local Context* active;
std::int32_t native_driver(std::uint8_t wait){++active->driver_calls;active->driver_argument=wait;return static_cast<std::int32_t>(active->driver_result);}
std::int32_t candidate_driver(void*,std::uint8_t wait){return native_driver(wait);}
struct ControlContext {
    Context common;Q::LandingControlState state;Q::LandingSolution solution;
    Q::RetainedTargetDecision held{};std::int8_t kind;std::uint8_t used,result;
    neptune::ui::interaction::Keys keys{};std::array<std::int16_t,256> async;
    std::uint32_t operations,key_count;std::array<std::uint16_t,16> operation_arguments;
    std::array<std::int32_t,16> key_events;alignas(16)std::array<std::uint8_t,0x6900> locals{};
    void schema(){common.schema();
#define F(r,v) common.fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2ca4d0,state.last_stamp);F(0x2ca4d8,state.last_milliseconds);F(0x2ca4e0,state.stalled);F(0x2ca4e4,state.last_error);F(0x2ca4e8,state.inverted);
        F(0x2c8824,solution);F(0x2a6798,common.frame.selection.result);F(0x2a542e,common.frame.selection.phase);F(0x2a542f,common.frame.selection.ready);
        F(0x5eafd0,keys.samples);F(0x5eb0d0,keys.stable);
#undef F
#define F(r,v) common.fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x100,held.primary);F(0x101,held.vehicle);F(0x102,held.marker);F(0x103,kind);F(0x104,used);F(0x105,result);
        F(0x108,operations);F(0x10c,key_count);F(0x110,operation_arguments);F(0x130,key_events);F(0x200,async);
#undef F
    }
};
thread_local ControlContext* control_active;
std::int32_t native_operation(std::uint16_t value){auto& e=*control_active;e.operation_arguments[e.operations++]=value;return 0;}
std::int32_t candidate_operation(void*,std::uint16_t value){return native_operation(value);}
std::int16_t native_key(std::int32_t index){auto& e=*control_active;e.key_events[e.key_count++]=index;return e.async[index];}
std::int16_t candidate_key(void*,std::int32_t index){return native_key(index);}
}
extern "C" unsigned landing_control_original(void*,void*);
asm(".text\n.globl landing_control_original\nlanding_control_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nxor %r11d,%r11d\nmov $1,%r13d\nmovzbl 0x6698(%rbp),%r14d\nmovss -0x80(%rbp),%xmm7\nmovss -0x74(%rbp),%xmm14\nmovss 0x177af0(%rcx),%xmm15\nlea 0x65b5c(%rcx),%rax\ncall landing_control_enter\nmovzbl %r12b,%eax\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "landing_control_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned landing_control_schema(std::uint64_t* out){auto e=std::make_unique<ControlContext>();e->schema();unsigned i=0,offset=0;for(auto& f:e->common.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(e->common.fields.size());}
extern "C" __declspec(dllexport) unsigned landing_control_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto storage=std::make_unique<ControlContext>();auto& e=*storage;e.schema();auto& c=e.common;std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}active=&c;control_active=&e;
    c.device.driver.check=&candidate_driver;c.device.driver.operation_e0=&candidate_operation;e.keys.async_state=&candidate_key;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto set=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};
        set(0x28dcb8,&native_driver);set(0x28dce0,&native_operation);set(0x10b620,&native_key);
        auto* rbp=e.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(-0x80,100.f);put(-0x74,2.f);put(0x68,20.f);put(0x80,std::array<std::uint32_t,4>{0x7fffffff,0x7fffffff,0x7fffffff,0x7fffffff});
        put(-0x70,std::array<std::uint32_t,4>{0x80000000,0x80000000,0x80000000,0x80000000});
        put(0x6698,e.kind);put(0x6690,e.used);put(0x66a8,e.held.primary);put(-0x43,e.held.vehicle);put(-0x44,e.held.marker);
        e.result=static_cast<std::uint8_t>(landing_control_original(image,rbp));
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::AimControllerContext controller{c.state,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::LandingControlContext context{e.state,controller,c.frame.selection,e.keys};
        e.result=Q::control_landing(e.solution,e.kind,e.held,e.used,context);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);active=nullptr;control_active=nullptr;
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
