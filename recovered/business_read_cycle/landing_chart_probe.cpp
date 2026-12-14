//Only the differential DLL executes mapped original code.
#include "landing_candidates_probe.cpp"
#include "landing_chart.hpp"
namespace {
struct ChartContext {
    Context common;Q::LandingChart chart;Q::LandingSolution solution;
    neptune::render_metrics::State metrics;Q::LandingChartParameters parameters;
    unsigned size;std::array<std::uint8_t,8192> draw;
    void schema(){common.schema();
#define F(r,v) common.fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c9c68,chart.extent);F(0x2c9c70,chart.center);F(0x2c9c78,chart.text);
        F(0x2c9c80,chart.line_step);F(0x2c9c84,chart.point_radius);F(0x2c9c88,chart.rings);F(0x2c9ca0,chart.points);
        F(0x2c8824,solution);F(0x2e8e68,metrics);
#undef F
#define F(r,v) common.fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x100,parameters);F(0x200,size);F(0x1000,draw);
#undef F
    }
};
}
extern "C" void landing_chart_original(void*,void*);
asm(".text\n.globl landing_chart_original\nlanding_chart_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nxor %r15d,%r15d\nmov $-1,%r13\nlea 0x64a34(%rcx),%rax\ncall landing_chart_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "landing_chart_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned landing_chart_schema(std::uint64_t* out){ChartContext e;e.schema();unsigned i=0,offset=0;for(auto& f:e.common.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(e.common.fields.size());}
extern "C" __declspec(dllexport) unsigned landing_chart_probe(std::uint8_t* packet,void* image,unsigned csr,unsigned capacity){
    ChartContext e;e.schema();auto& c=e.common;auto& p=e.parameters;std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    neptune::draw::Writer writer{e.draw.data(),e.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto set=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};
        set(0x2e7f80,writer.cursor);set(0x2e7f88,writer.end);auto* cursor=base+0x2e7f80;set(0x2e7f90,cursor);
        auto* rbp=c.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(0x118,p.offset);put(-0x58,p.half);put(0x6c,p.maximum_radius);put(-0x28,p.text_gap);put(-0x74,p.cross_stroke);
        constexpr float turn=6.283185482025146484375f;put(0xa0,turn);
        constexpr std::array<int,6> counts{8,14,16,20,20,22};put(0x920,counts);
        constexpr std::array<std::uint32_t,6> radii{0x3e4ccccd,0x3ecccccd,0x3f19999a,0x3f59999a,0x3f933333,0x3fc00000};put(0x160,radii);
        landing_chart_original(image,rbp);std::memcpy(&writer.cursor,base+0x2e7f80,8);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else Q::draw_landing_chart(e.chart,e.solution,c.state,e.metrics,p,writer);
    const auto after=_mm_getcsr();_mm_setcsr(old);e.size=static_cast<unsigned>(writer.cursor-e.draw.data());
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
