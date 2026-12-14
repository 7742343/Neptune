#include "landing_candidates_probe.cpp"
#include "landing_simple.hpp"
namespace {
struct SimpleContext {
    Context common;Q::LandingSolution solution;Q::LandingSimpleParameters parameters;
    neptune::frame_results::Outputs camera{};Q::LandingPoint position;Q::ProjectionState projection;
    neptune::render_metrics::State metrics;neptune::frame_reads::Selection selection{};
    unsigned language,color,size;std::array<char16_t,64> label;std::array<std::uint8_t,8192> draw;
    void schema(){common.schema();
#define F(r,v) common.fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c8824,solution);F(0x2876e0,position);F(0x2876ec,projection.x_scale);F(0x2876fc,projection.y_scale);F(0x287700,projection.matrix);
        F(0x2e8e68,metrics);F(0x2a542e,selection.phase);F(0x2a542f,selection.ready);F(0x28eff4,language);
#undef F
#define F(r,v) common.fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x100,parameters);F(0x300,color);F(0x304,size);F(0x308,label);F(0x1000,draw);
#undef F
    }
};
}
extern "C" void landing_simple_original(void*,void*);
asm(".text\n.globl landing_simple_original\nlanding_simple_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nxor %edi,%edi\nmov $1,%r13d\nmov $0xff4513d7,%r12d\nmov -0xc(%rbp),%esi\nmovss -0x78(%rbp),%xmm9\nmovss -0x5c(%rbp),%xmm11\nlea 0x654a8(%rcx),%rax\ncall landing_simple_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "landing_simple_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned landing_simple_schema(std::uint64_t* out){SimpleContext e;e.schema();unsigned i=0,offset=0;for(auto& f:e.common.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(e.common.fields.size());}
extern "C" __declspec(dllexport) unsigned landing_simple_probe(std::uint8_t* packet,void* image,unsigned csr,unsigned capacity){
    SimpleContext e;e.schema();auto& c=e.common;auto& p=e.parameters;std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}std::memcpy(e.camera.position.data(),e.position.data(),12);
    const char16_t* label=u"[initial]";e.label.fill(0);
    neptune::draw::Writer writer{e.draw.data(),e.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    Q::ProjectionDerived derived{};Q::AimProjectionContext projection{e.camera,e.projection,derived,e.metrics};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto set=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};
        set(0x2e7f80,writer.cursor);set(0x2e7f88,writer.end);auto* cursor=base+0x2e7f80;set(0x2e7f90,cursor);set(0x2a75c0,label);
        auto* rbp=c.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(-0x40,c.point);put(-0x78,p.origin[0]);put(-0x5c,p.origin[1]);put(0x34,p.origin[2]);put(-0xc,e.color);
        put(-0x74,p.two);put(-0x48,p.radians);put(-0x80,p.percent);put(-0x58,p.half);put(-8,p.quarter);put(-0x7c,p.one);
        put(-0x60,p.text_fraction);put(-0x20,p.cross_radius);
        landing_simple_original(image,rbp);std::memcpy(&writer.cursor,base+0x2e7f80,8);std::memcpy(&label,base+0x2a75c0,8);std::memcpy(c.point.data(),rbp-0x40,12);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{Q::LandingSimpleContext context{e.solution,e.selection,projection,e.language,label,writer};Q::draw_simple_landing(c.point,e.color,p,context);}
    const auto after=_mm_getcsr();_mm_setcsr(old);e.size=static_cast<unsigned>(writer.cursor-e.draw.data());
    for(unsigned i=0;i+1<e.label.size()&&label[i];++i)e.label[i]=label[i];
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
