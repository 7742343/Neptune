// Test-only original native63BE0..63E40 adapter.
#include "retained_draw.hpp"
#include <xmmintrin.h>
#include <cstdio>
namespace Q=neptune::business_read_cycle;
namespace {
struct Input{
    Q::RetainedTargetPosition target;Q::RetainedDrawParameters parameters;
    std::uint32_t language;std::uint8_t phase,ready;
    std::array<float,3> camera;Q::ProjectionState projection;neptune::render_metrics::State metrics;
};
struct Output{Q::RetainedTargetPosition target;std::uint32_t route,size,csr;std::array<char16_t,32> label;std::array<std::uint8_t,4096> draw;};
LONG WINAPI fault(EXCEPTION_POINTERS* info){
    if(info->ExceptionRecord->ExceptionCode==EXCEPTION_ACCESS_VIOLATION){const auto& r=*info->ContextRecord;
        std::fprintf(stderr,"AV rip=%llx rsp=%llx rcx=%llx rdx=%llx r8=%llx r9=%llx at=%llx\n",
            r.Rip,r.Rsp,r.Rcx,r.Rdx,r.R8,r.R9,static_cast<unsigned long long>(info->ExceptionRecord->ExceptionInformation[1]));std::fflush(stderr);}
    return EXCEPTION_CONTINUE_SEARCH;
}
}
extern "C" unsigned retained_draw_original_stage(void*,void*);
asm(".text\n.globl retained_draw_original_stage\nretained_draw_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nmovzbl 0x6698(%rbp),%r14d\nxor %r11d,%r11d\nxorps %xmm10,%xmm10\nmov $1,%r13d\nlea 0x63be0(%rcx),%rax\ncall retained_draw_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "retained_draw_stage_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned retained_draw_schema(std::uint32_t* out){
    const std::uint32_t fields[]={sizeof(Input),sizeof(Output),offsetof(Input,target),offsetof(Input,parameters),offsetof(Input,language),offsetof(Input,phase),offsetof(Input,ready),offsetof(Input,camera),offsetof(Input,projection),offsetof(Input,metrics),offsetof(Output,target),offsetof(Output,route),offsetof(Output,size),offsetof(Output,csr),offsetof(Output,label),offsetof(Output,draw)};
    std::memcpy(out,fields,sizeof(fields));return sizeof(fields)/4;
}
extern "C" __declspec(dllexport) void retained_draw_probe(const void* input,void* output,void* image,unsigned csr,unsigned capacity){
    [[maybe_unused]]static const auto handler=AddVectoredExceptionHandler(1,fault);
    Input in;Output out;std::memcpy(&in,input,sizeof(in));std::memcpy(&out,output,sizeof(out));out.target=in.target;out.label.fill(0);
    const char16_t* label=u"[initial]";
    neptune::draw::Writer writer{out.draw.data(),out.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    neptune::frame_results::Outputs camera{};std::memcpy(camera.position.data(),in.camera.data(),12);Q::ProjectionDerived derived{};
    const Q::AimProjectionContext projection{camera,in.projection,derived,in.metrics};
    neptune::frame_reads::Selection selection{};selection.phase=in.phase;selection.ready=in.ready;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);const auto put=[&](unsigned r,const void* p,unsigned n){std::memcpy(base+r,p,n);};
        put(0x2876e0,in.camera.data(),12);put(0x2876ec,&in.projection.x_scale,4);put(0x2876fc,&in.projection.y_scale,4);put(0x287700,in.projection.matrix.data(),64);put(0x2e8e68,&in.metrics,sizeof(in.metrics));
        put(0x2a542e,&in.phase,1);put(0x2a542f,&in.ready,1);put(0x28eff4,&in.language,4);put(0x2876a0,&in.parameters.screen_center,8);put(0x2a75c0,&label,8);
        put(0x2e7f80,&writer.cursor,8);put(0x2e7f88,&writer.end,8);auto* cursor=base+0x2e7f80;put(0x2e7f90,&cursor,8);
        alignas(16) std::array<std::uint8_t,0x6900> locals{};auto* rbp=locals.data()+0x100;
        std::memcpy(rbp-0x40,in.target.point.data(),12);rbp[0x6698]=static_cast<std::uint8_t>(in.target.preview_kind);
        std::memcpy(rbp+0x70,&in.parameters.elevation,4);std::memcpy(rbp-0x60,&in.parameters.stroke,4);std::memcpy(rbp+0x268,&in.parameters.text_gap,4);
        out.route=retained_draw_original_stage(image,rbp);std::memcpy(out.target.point.data(),rbp-0x40,12);std::memcpy(&writer.cursor,base+0x2e7f80,8);std::memcpy(&label,base+0x2a75c0,8);
    }else{
        Q::RetainedDrawState state{label};Q::RetainedDrawContext context{state,selection,in.language,projection,writer};
        out.route=Q::draw_retained_target(out.target,in.parameters,context);label=state.label;
    }
    out.csr=_mm_getcsr();_mm_setcsr(old);out.size=static_cast<std::uint32_t>(writer.cursor-out.draw.data());
    for(unsigned i=0;i+1<out.label.size()&&label[i];++i)out.label[i]=label[i];
    std::memcpy(output,&out,sizeof(out));
}
