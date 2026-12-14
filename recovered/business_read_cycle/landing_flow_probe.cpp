// Original continuous flow, with no interception between its internal stages.
#include "landing_evaluation_probe.cpp"
#include "landing_flow.hpp"
#include <bit>
#include <memory>
#include <string_view>
namespace {
struct FlowContext {
    EvaluationContext evaluation;Q::LandingSolution solution;Q::LandingChart chart;Q::LandingLabels labels;
    neptune::frame_reads::Selection selection{};std::int8_t kind;std::uint8_t detailed;
    neptune::render_metrics::State metrics;neptune::frame_results::Outputs camera{};
    Q::LandingPoint position;Q::ProjectionState projection;unsigned language,font_mode,color,size;
    std::array<char16_t,64> message;std::array<std::uint8_t,8192> draw;
    std::array<neptune::font::FontGroup,512> groups{};std::array<neptune::font::GlyphSlot,4096> glyphs{};
    alignas(16)std::array<std::uint8_t,0x6900> locals{};
    void schema(){evaluation.schema();auto& fields=evaluation.common.fields;
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c8824,solution);F(0x2c9c68,chart.extent);F(0x2c9c70,chart.center);F(0x2c9c78,chart.text);
        F(0x2c9c80,chart.line_step);F(0x2c9c84,chart.point_radius);F(0x2c9c88,chart.rings);F(0x2c9ca0,chart.points);F(0x2c9fd0,labels);
        F(0x2a542e,selection.phase);F(0x2a542f,selection.ready);F(0x20adb0,kind);F(0x2a619a,detailed);F(0x28eff4,language);
        F(0x2e8e68,metrics);F(0x2876e0,position);F(0x2876ec,projection.x_scale);F(0x2876fc,projection.y_scale);F(0x287700,projection.matrix);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x300,font_mode);F(0x304,color);F(0x308,size);F(0x310,message);F(0x1000,draw);
#undef F
    }
    void prepare_font(){
        if(!font_mode)return;
        const auto size=metrics.line_heights[3];const auto bits=std::bit_cast<std::uint32_t>(size);
        auto& group=groups[(bits^(bits>>16))&511];group.size=size;group.occupied=1;group.glyphs=glyphs.data();group.vertical.ascender=size+.25f;
        const auto put=[&](char16_t cp){auto index=unsigned(cp)&4095u;while(glyphs[index].occupied){if(glyphs[index].codepoint==cp)return;index=(index+1)&4095u;}
            auto& slot=glyphs[index];slot.codepoint=cp;slot.occupied=1;slot.ready=font_mode!=2||cp%7!=0;
            slot.metrics.advance=static_cast<float>(cp%9+3);slot.metrics.bearing=static_cast<float>(cp%3)-.5f;};
        for(char16_t cp=32;cp<127;++cp)if(font_mode!=2||cp%5!=0)put(cp);
        for(const auto cp:std::u16string_view(u"命中率刻度时间●角度就位开火爆炸被障碍遮挡落点偏离全部方向无法切换目标"))put(cp);
    }
};
}
extern "C" void landing_flow_original(void*,void*,const float*,std::uint32_t);
asm(".text\n.globl landing_flow_original\nlanding_flow_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nmovss (%r8),%xmm13\nmovss 4(%r8),%xmm14\nmovss 8(%r8),%xmm12\nmov $1,%r13d\nxor %edi,%edi\nmov %r9d,%esi\nmov $0xff4513d7,%r12d\nmov %rcx,%r14\nmovss -0x78(%rbp),%xmm9\nmovss -0x5c(%rbp),%xmm11\nlea 0x63e40(%rcx),%rax\ncall landing_flow_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "landing_flow_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned landing_flow_schema(std::uint64_t* out){auto e=std::make_unique<FlowContext>();e->schema();unsigned i=0,offset=0;for(auto& f:e->evaluation.common.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(e->evaluation.common.fields.size());}
extern "C" __declspec(dllexport) unsigned landing_flow_probe(std::uint8_t* packet,void* image,void* scene0,void* scene1,
    G::Intersect intersect,G::GeometryTransform transform,G::Occluded query,G::OccludedPacket four,G::OccludedPacket eight,G::OccludedPacket sixteen,unsigned csr,unsigned capacity){
    auto storage=std::make_unique<FlowContext>();auto& e=*storage;e.schema();auto& v=e.evaluation;auto& c=v.common;std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}e.prepare_font();
    G::Publication publication{};publication.enabled=(v.flags&1)!=0;publication.ready=(v.flags&4)!=0;publication.origin=v.geometry_origin;
    const std::uint8_t valid=(v.flags&2)!=0;G::ScenePair scenes{};scenes.scenes={scene0,scene1};
    const G::OcclusionApi api{query,four,eight,sixteen};G::OcclusionContext occlusion{publication,valid,scenes,api};G::HitContext hit{publication,valid,scenes,intersect,transform};
    std::memcpy(e.camera.position.data(),e.position.data(),12);Q::ProjectionDerived derived{};Q::AimProjectionContext projection{e.camera,e.projection,derived,e.metrics};
    const char16_t* message=u"[initial]";e.message.fill(0);neptune::font::FontCache fonts{e.groups.data(),nullptr,nullptr,{},nullptr};
    neptune::draw::Writer writer{e.draw.data(),e.draw.data()+capacity,nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        const auto set=[&](unsigned r,const auto& value){std::memcpy(base+r,&value,sizeof(value));};
        set(0x2a49c0,publication.enabled);set(0x2a49c1,valid);set(0x2a49c2,publication.ready);set(0x2a49e0,publication.origin);
        set(0x2e7f80,writer.cursor);set(0x2e7f88,writer.end);set(0x2e7f90,base+0x2e7f80);set(0x2a75c0,message);auto* groups=e.groups.data();set(0x2e7f30,groups);base[0x2e8200]=0;
        auto* rbp=e.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(-0x78,v.parameters.origin[0]);put(-0x5c,v.parameters.origin[1]);put(0x34,v.parameters.origin[2]);put(-0x40,v.seed);put(-0xc,e.color);
        put(0x18,500.f);put(-8,.25f);put(-0x58,.5f);put(-0x7c,1.f);put(-0x48,std::bit_cast<float>(0x3c8efa35u));
        put(0xb8,10.f);put(0x70,30.f);put(0x1ac,150.f);put(0x148,200.f);put(0xa8,0.f);put(0xa0,std::bit_cast<float>(0x40c90fdbu));
        put(0x74,c.score);put(-0x18,.8f);put(0x60,std::bit_cast<float>(0x7f7fffffu));put(0x118,.35f);put(0x6c,1.5f);put(-0x28,.6f);put(-0x74,2.f);
        put(-0x80,100.f);put(0x64,.3f);put(-0x60,1.2f);put(-0x20,8.f);put(0x98,5.f);put(0x6698,e.kind);
        landing_flow_original(image,rbp,c.point.data(),e.color);std::memcpy(&c.score,rbp+0x74,4);std::memcpy(v.seed.data(),rbp-0x40,12);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);std::memcpy(&message,base+0x2a75c0,8);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::LandingFlowContext context{c.state,e.solution,e.chart,e.labels,e.selection,e.kind,e.detailed,e.language,message,projection,fonts,writer,hit,occlusion};
        Q::landing_flow(v.seed,c.point,v.parameters.origin,e.color,c.score,context);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);e.size=static_cast<unsigned>(writer.cursor-e.draw.data());
    for(unsigned i=0;i+1<e.message.size()&&message[i];++i)e.message[i]=message[i];
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
