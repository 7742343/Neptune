// Reuse only the test packet schema; none of this file is production-linked.
#include "landing_candidates_probe.cpp"
#include "landing_stage.hpp"
namespace G=neptune::business_read_cycle::geometry;
namespace {
struct EvaluationContext {
    Context common;Q::LandingEvaluationParameters parameters;std::uint32_t flags;Q::LandingPoint geometry_origin,seed;
    void schema(){common.schema();common.fields.push_back({P+0x100,sizeof(parameters),&parameters});
        common.fields.push_back({P+0x200,sizeof(flags),&flags});common.fields.push_back({P+0x204,sizeof(geometry_origin),&geometry_origin});
        common.fields.push_back({P+0x210,sizeof(seed),&seed});}
};
}
extern "C" void landing_evaluation_original(void*,void*,const float*,unsigned);
asm(".text\n.globl landing_evaluation_original\nlanding_evaluation_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nmovss (%r8),%xmm13\nmovss 4(%r8),%xmm14\nmovss 8(%r8),%xmm12\nmov $1,%r13d\nxor %edi,%edi\nxor %r15d,%r15d\nmov %rcx,%r14\nlea 0x63fcf(%rcx),%rax\ntest %r9d,%r9d\njz landing_evaluation_call\nlea 0x63e6a(%rcx),%rax\nlanding_evaluation_call:\ncall landing_evaluation_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "landing_evaluation_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned landing_evaluation_schema(std::uint64_t* out){EvaluationContext e;e.schema();unsigned i=0,offset=0;for(auto& f:e.common.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(e.common.fields.size());}
unsigned evaluation_probe(bool continuous,std::uint8_t* packet,void* image,void* scene0,void* scene1,
    G::Intersect intersect,G::GeometryTransform transform,G::Occluded query,G::OccludedPacket four,G::OccludedPacket eight,G::OccludedPacket sixteen,unsigned csr){
    EvaluationContext e;e.schema();auto& c=e.common;auto& p=e.parameters;std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    G::Publication publication{};publication.enabled=(e.flags&1)!=0;publication.ready=(e.flags&4)!=0;publication.origin=e.geometry_origin;
    const std::uint8_t valid=(e.flags&2)!=0;G::ScenePair scenes{};scenes.scenes={scene0,scene1};
    const G::OcclusionApi api{query,four,eight,sixteen};G::OcclusionContext occlusion{publication,valid,scenes,api};G::HitContext hit{publication,valid,scenes,intersect,transform};
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        base[0x2a49c0]=publication.enabled;base[0x2a49c1]=valid;base[0x2a49c2]=publication.ready;std::memcpy(base+0x2a49e0,e.geometry_origin.data(),12);
        auto* rbp=c.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
        put(-0x78,p.origin[0]);put(-0x5c,p.origin[1]);put(0x34,p.origin[2]);put(0x18,c.radius);
        put(-8,p.round_threshold);put(-0x58,p.half);put(-0x7c,p.one);put(-0x48,p.radians);
        put(0xb8,p.collision_offset);put(0x70,p.elevation);put(0x1ac,p.body_upper);put(0x148,p.body_radius);const float zero=0;put(0xa8,zero);
        if(continuous){put(-0x40,e.seed);const float turn=6.283185482025146484375f;put(0xa0,turn);
            put(0x74,c.score);put(-0x18,c.parameters.medium);put(0x60,c.parameters.limit);}
        landing_evaluation_original(image,rbp,c.point.data(),continuous);
        if(continuous)std::memcpy(&c.score,rbp+0x74,4);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else if(continuous)Q::select_landing_candidates(c.state,e.seed,c.point,c.radius,p,c.score,c.parameters,hit,occlusion);
    else Q::evaluate_landing_candidates(c.state,c.point,c.radius,p,hit,occlusion);
    const auto after=_mm_getcsr();_mm_setcsr(old);offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
#define PROBE(name,continuous) extern "C" __declspec(dllexport) unsigned name(std::uint8_t* packet,void* image,void* scene0,void* scene1, \
    G::Intersect intersect,G::GeometryTransform transform,G::Occluded query,G::OccludedPacket four,G::OccludedPacket eight,G::OccludedPacket sixteen,unsigned csr){ \
    return evaluation_probe(continuous,packet,image,scene0,scene1,intersect,transform,query,four,eight,sixteen,csr);}
PROBE(landing_evaluation_probe,false)
PROBE(landing_stage_probe,true)
#undef PROBE
