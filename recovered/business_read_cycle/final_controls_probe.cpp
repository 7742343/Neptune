// Test-only original CPU boundary adapter; no target image in production.
#include "final_controls.hpp"
#include <vector>
#include <memory>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    neptune::frame_reads::State frame{};Q::ObjectState object{};neptune::config::Storage options{};
    neptune::ui::interaction::Keys keys{};Q::FinalControlState state{};std::uint8_t vehicle{};
    std::array<std::int16_t,256> async{};std::uint32_t route{},held{};std::vector<std::int32_t> events;std::vector<Field> fields;
    alignas(16) std::array<std::uint8_t,0x6900> locals{};
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a60e0,options.values);F(0x291b97,frame.chains.blocked);F(0x2a66c0,frame.controls.ready_a);
        F(0x2a6559,object.previous_config);F(0x2a66c1,object.current_results);
        F(0x2c3f98,state.distance_limit);F(0x20ad50,state.preferred_bone_mask);F(0x2a75bc,state.smoothing);F(0x2a7583,state.auto_fire);F(0x2a7581,vehicle);
        F(0x5eafd0,keys.samples);F(0x5eb0d0,keys.stable);
#undef F
        fields.push_back({P,sizeof(async),async.data()});fields.push_back({P+0x1000,4,&route});fields.push_back({P+0x1004,4,&held});
    }
};
Context* current{};
std::int16_t key(void* user,std::int32_t index){auto& c=*static_cast<Context*>(user);c.events.push_back(index);return c.async[index];}
std::int16_t native_key(std::int32_t index){return key(current,index);}
}
extern "C" unsigned final_controls_original_stage(void*,void*,std::uint32_t*);
asm(".text\n.globl final_controls_original_stage\nfinal_controls_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %r8,192(%rsp)\nmov %rdx,%rbp\nxor %edi,%edi\nlea 0x5dcc3(%rcx),%r11\ncall final_controls_stage_enter\n"
    "mov 192(%rsp),%r8\nmovzbl %dil,%edx\nmov %edx,(%r8)\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "final_controls_stage_enter:\nsub $32,%rsp\nxor %eax,%eax\nxorps %xmm10,%xmm10\nmovss -0x80(%rbp),%xmm14\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned final_controls_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned final_controls_probe(std::uint8_t* packet,std::int32_t* events,void* image,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    c.keys.user=&c;c.keys.async_state=key;const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        auto* api=&native_key;std::memcpy(base+0x10b620,&api,8);current=&c;const float hundred=100.f;std::memcpy(c.locals.data()+0x80,&hundred,4);
        c.route=final_controls_original_stage(image,c.locals.data()+0x100,&c.held);current=nullptr;
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        const auto decision=Q::prepare_final_controls(c.state,c.vehicle,c.frame,c.object,c.options,c.keys);c.route=static_cast<unsigned>(decision.route);c.held=decision.held;
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);events[0]=static_cast<std::int32_t>(c.events.size());if(!c.events.empty())std::memcpy(events+1,c.events.data(),c.events.size()*4);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
