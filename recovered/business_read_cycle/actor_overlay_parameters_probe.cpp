#include "actor_overlay_parameters.hpp"
#include <array>
#include <cstring>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
extern "C" void overlay_original_stage(void*,void*);
asm(".text\n.globl overlay_original_stage\noverlay_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nmov $31,%edi\nmov $63,%esi\nmov $0x8421085,%ebx\nmov $0xffffff00,%r14d\nmov $0x4104105,%r10d\n"
    "mov 0x2a61e6(%rcx),%r11b\nlea 0x5a9f2(%rcx),%rax\ncall *%rax\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n");
extern "C" __declspec(dllexport) unsigned actor_overlay_parameters_probe(const unsigned char* options,const unsigned char* metrics,unsigned char* result,void* image,unsigned csr){
    neptune::config::Storage c{};neptune::render_metrics::State m{};Q::ActorOverlayParameters s{};
    std::memcpy(c.values.data(),options,c.values.size());std::memcpy(&m,metrics,sizeof(m));std::memcpy(&s,result,sizeof(s));
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* b=static_cast<unsigned char*>(image);std::memcpy(b+0x2a60e0,c.values.data(),c.values.size());std::memcpy(b+0x2e8e68,&m,sizeof(m));std::memcpy(b+0x2c3e98,&s,sizeof(s));
        std::array<unsigned char,0x400> locals{};auto* rbp=locals.data()+0x100;
        const auto f=[&](int o,float v){std::memcpy(rbp+o,&v,4);};f(-0x80,100.f);f(-0xc,15.f);f(0x68,20.f);
        overlay_original_stage(b,rbp);std::memcpy(&s,b+0x2c3e98,sizeof(s));
    }else Q::prepare_actor_overlay(s,c,m);
    const auto after=_mm_getcsr();_mm_setcsr(old);std::memcpy(result,&s,sizeof(s));return after;
}
