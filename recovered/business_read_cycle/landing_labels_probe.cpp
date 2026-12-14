#include "landing_chart_probe.cpp"
#include "landing_labels.hpp"
#include <bit>
#include <memory>
#include <string_view>
namespace {
struct LabelContext {
    ChartContext chart;Q::LandingLabels labels;neptune::frame_reads::Selection selection{};
    std::int8_t kind;std::uint32_t language,color,font_mode;Q::LandingLabelParameters parameters;
    std::array<neptune::font::FontGroup,512> groups{};std::array<neptune::font::GlyphSlot,4096> glyphs{};
    void schema(){chart.schema();
#define F(r,v) chart.common.fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c9fd0,labels);F(0x2a542e,selection.phase);F(0x2a542f,selection.ready);F(0x20adb0,kind);F(0x28eff4,language);
#undef F
#define F(r,v) chart.common.fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x300,parameters);F(0x340,font_mode);F(0x344,color);
#undef F
    }
    void prepare_font(){
        if(!font_mode)return;
        const auto size=chart.metrics.line_heights[3];const auto bits=std::bit_cast<std::uint32_t>(size);
        auto& group=groups[(bits^(bits>>16))&511];group.size=size;group.occupied=1;group.glyphs=glyphs.data();group.vertical.ascender=size+.25f;
        const auto put=[&](char16_t cp){auto index=unsigned(cp)&4095u;while(glyphs[index].occupied){if(glyphs[index].codepoint==cp)return;index=(index+1)&4095u;}
            auto& slot=glyphs[index];slot.codepoint=cp;slot.occupied=1;slot.ready=font_mode!=2||cp%7!=0;
            slot.metrics.advance=static_cast<float>(cp%9+3);slot.metrics.bearing=static_cast<float>(cp%3)-.5f;};
        for(char16_t cp=32;cp<127;++cp)if(font_mode!=2||cp%5!=0)put(cp);
        for(const auto cp:std::u16string_view(u"命中率刻度时间●角度就位开火爆炸被障碍遮挡落点偏离全部方向无法切换目标"))put(cp);
    }
};
}
extern "C" void landing_labels_original(void*,void*,unsigned);
asm(".text\n.globl landing_labels_original\nlanding_labels_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %r8d,%r9d\nmov %rdx,%rbp\nxorps %xmm10,%xmm10\nxor %r15d,%r15d\nmov $-1,%r13\nmov $0xffe5f2f1,%r12d\nmov -0xc(%rbp),%esi\nmovss -0x58(%rbp),%xmm11\nmovss 0x6c(%rbp),%xmm12\nlea 0x64f3f(%rcx),%rax\ntest %r9d,%r9d\njz landing_labels_call\nlea 0x64a34(%rcx),%rax\nlanding_labels_call:\nmovss 0x2c8828(%rcx),%xmm2\nmov %rcx,%r8\nmov 0x2c9b94(%rcx),%ecx\ncall landing_labels_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "landing_labels_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned landing_labels_schema(std::uint64_t* out){auto e=std::make_unique<LabelContext>();e->schema();unsigned i=0,offset=0;for(auto& f:e->chart.common.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(e->chart.common.fields.size());}
unsigned labels_probe(bool continuous,std::uint8_t* packet,void* image,unsigned csr,unsigned capacity){
    auto owner=std::make_unique<LabelContext>();auto& e=*owner;e.schema();auto& c=e.chart;auto& p=e.parameters;std::size_t offset=0;
    for(auto& f:c.common.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}e.prepare_font();
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    neptune::font::FontCache fonts{e.groups.data(),nullptr,nullptr,{},nullptr};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);
        for(auto& f:c.common.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto set=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};
        set(0x2e7f80,writer.cursor);set(0x2e7f88,writer.end);auto* cursor=base+0x2e7f80;set(0x2e7f90,cursor);auto* groups=e.groups.data();set(0x2e7f30,groups);base[0x2e8200]=0;
        auto* rbp=c.common.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(-0x74,p.two);put(-0x48,p.radians);put(-0x80,p.percent);put(-0x58,p.half);put(-0x18,p.horizontal_padding);
        put(0x64,p.vertical_padding);put(0x6c,p.maximum_radius);put(-0xc,e.color);
        if(continuous){put(0x118,c.parameters.offset);put(-0x28,c.parameters.text_gap);
            constexpr float turn=6.283185482025146484375f;put(0xa0,turn);
            constexpr std::array<int,6> counts{8,14,16,20,20,22};put(0x920,counts);
            constexpr std::array<std::uint32_t,6> radii{0x3e4ccccd,0x3ecccccd,0x3f19999a,0x3f59999a,0x3f933333,0x3fc00000};put(0x160,radii);}
        landing_labels_original(image,rbp,continuous);std::memcpy(&writer.cursor,base+0x2e7f80,8);
        for(auto& f:c.common.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        if(continuous)Q::draw_landing_chart(c.chart,c.solution,c.common.state,c.metrics,c.parameters,writer);
        Q::draw_landing_labels(e.labels,c.chart,c.solution,c.common.state,e.selection,e.kind,e.language,e.color,c.metrics,p,fonts,writer);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);c.size=static_cast<unsigned>(writer.cursor-c.draw.data());
    offset=0;for(auto& f:c.common.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
extern "C" __declspec(dllexport) unsigned landing_labels_probe(std::uint8_t* packet,void* image,unsigned csr,unsigned capacity){return labels_probe(false,packet,image,csr,capacity);}
extern "C" __declspec(dllexport) unsigned landing_overlay_probe(std::uint8_t* packet,void* image,unsigned csr,unsigned capacity){return labels_probe(true,packet,image,csr,capacity);}
