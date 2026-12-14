// Test-only raw original entry; the production library never links this file.
#include "landing_help.hpp"
#include <bit>
#include <cstring>
#include <memory>
#include <string_view>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context {
    Q::LandingHelpParameters parameters;neptune::render_metrics::State metrics;
    std::int8_t kind;std::uint8_t detailed;unsigned language,font_mode,size;
    std::array<char16_t,64> label;std::array<std::uint8_t,8192> draw;
    std::array<neptune::font::FontGroup,512> groups{};
    std::array<neptune::font::GlyphSlot,4096> glyphs{};
    std::vector<Field> fields;alignas(16) std::array<std::uint8_t,0x1000> locals{};
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2e8e68,metrics);F(0x20adb0,kind);F(0x2a619a,detailed);F(0x28eff4,language);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,parameters);F(0x100,font_mode);F(0x104,size);F(0x108,label);F(0x1000,draw);
#undef F
    }
    void prepare_font(){
        if(!font_mode)return;
        const auto height=metrics.line_heights[3];const auto bits=std::bit_cast<std::uint32_t>(height);
        auto& group=groups[(bits^(bits>>16))&511];group.size=height;group.occupied=1;group.glyphs=glyphs.data();group.vertical.ascender=height+.25f;
        const auto put=[&](char16_t cp){auto index=unsigned(cp)&4095u;while(glyphs[index].occupied){if(glyphs[index].codepoint==cp)return;index=(index+1)&4095u;}
            auto& slot=glyphs[index];slot.codepoint=cp;slot.occupied=1;slot.ready=font_mode!=2||cp%7!=0;
            slot.metrics.advance=static_cast<float>(cp%9+3);slot.metrics.bearing=static_cast<float>(cp%3)-.5f;};
        for(char16_t cp=32;cp<127;++cp)if(font_mode!=2||cp%5!=0)put(cp);
        for(const auto cp:std::u16string_view(u"切换目标"))put(cp);
    }
};
}
extern "C" void landing_help_original(void*,void*);
asm(".text\n.globl landing_help_original\nlanding_help_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nxor %r11d,%r11d\nmov $0x1200,%edi\nmov $1,%r13d\nmov $0xffe5f2f1,%r12d\nlea 0x175a38(%rcx),%r15\n"
    "movss -0x60(%rbp),%xmm8\nmovss -0x18(%rbp),%xmm9\nmovss -0x58(%rbp),%xmm11\nmovss 0x6c(%rbp),%xmm12\nmovss 0x64(%rbp),%xmm13\nlea 0x65999(%rcx),%rax\ncall landing_help_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "landing_help_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned landing_help_schema(std::uint64_t* out){auto e=std::make_unique<Context>();e->schema();unsigned i=0,offset=0;for(auto& f:e->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(e->fields.size());}
extern "C" __declspec(dllexport) unsigned landing_help_probe(std::uint8_t* packet,void* image,unsigned csr,unsigned capacity){
    auto storage=std::make_unique<Context>();auto& e=*storage;e.schema();auto& p=e.parameters;std::size_t offset=0;
    for(auto& f:e.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}e.prepare_font();
    const char16_t* label=u"[initial]";e.label.fill(0);
    neptune::draw::Writer writer{e.draw.data(),e.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    neptune::font::FontCache fonts{e.groups.data(),nullptr,nullptr,{},nullptr};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);
        for(auto& f:e.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto set=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};
        set(0x2e7f80,writer.cursor);set(0x2e7f88,writer.end);auto* cursor=base+0x2e7f80;set(0x2e7f90,cursor);set(0x2a75c0,label);
        auto* groups=e.groups.data();set(0x2e7f30,groups);base[0x2e8200]=0;
        auto* rbp=e.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(-0x60,p.text_fraction);put(0x98,p.line_offset);put(-0x58,p.half);put(-0x18,p.horizontal_padding);put(0x64,p.vertical_padding);put(0x6c,p.inset);
        landing_help_original(image,rbp);std::memcpy(&writer.cursor,base+0x2e7f80,8);std::memcpy(&label,base+0x2a75c0,8);
        for(auto& f:e.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else Q::draw_landing_help(e.kind,e.detailed,e.language,p,e.metrics,label,fonts,writer);
    const auto after=_mm_getcsr();_mm_setcsr(old);e.size=static_cast<unsigned>(writer.cursor-e.draw.data());
    for(unsigned i=0;i+1<e.label.size()&&label[i];++i)e.label[i]=label[i];
    offset=0;for(auto& f:e.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
