// EB2 differential test only; no original-code thunk is production-linked.
#include "landing_candidates.hpp"
#include <cstring>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context {
    Q::LandingCandidates state;Q::LandingPoint point;float radius,turn;
    Q::LandingRankParameters parameters;float score,pitch,time;
    std::vector<Field> fields;alignas(16) std::array<std::uint8_t,0x1100> locals{};
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2c8830,state.points);F(0x2c8cf0,state.valid);F(0x2c8d60,state.collided);
        F(0x2c8dd0,state.pitch);F(0x2c8f70,state.yaw);F(0x2c9110,state.time);F(0x2c92b0,state.weight);
        F(0x2c9450,state.landing);F(0x2c9910,state.distance);F(0x2c9ab0,state.occluded);F(0x2c9b20,state.viable);
        F(0x2c9b88,state.solution);F(0x2c9b94,state.selected);F(0x2c9ba0,state.body);F(0x2c9c60,state.viable_count);F(0x2c9c64,state.coverage);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,point);F(0x10,radius);F(0x14,turn);F(0x20,parameters);F(0x30,score);F(0x34,pitch);F(0x38,time);
#undef F
    }
};
}
extern "C" void landing_original_stage(void*,void*,unsigned);
asm(".text\n.globl landing_original_stage\nlanding_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxor %edi,%edi\nxor %r15d,%r15d\nmov $1,%r13d\nmov %rcx,%r14\nxorps %xmm10,%xmm10\nlea 0x63e6a(%rcx),%rax\ntest %r8d,%r8d\njz landing_call\nlea 0x64707(%rcx),%rax\nlanding_call:\ncall landing_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "landing_stage_enter:\nsub $32,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned landing_candidates_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned landing_candidates_probe(unsigned mode,std::uint8_t* packet,void* image,unsigned csr){
    Context c;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        if(mode<2){auto* rbp=c.locals.data()+0x100;const auto put=[&](int n,const auto& value){std::memcpy(rbp+n,&value,sizeof(value));};
            put(-0x40,c.point);put(0x18,c.radius);put(0xa0,c.turn);put(0x74,c.score);
            put(-0x7c,c.parameters.one);put(-0x18,c.parameters.medium);put(-8,c.parameters.quarter);put(0x60,c.parameters.limit);const float zero=0;put(0xa8,zero);
            landing_original_stage(image,rbp,mode);std::memcpy(&c.score,rbp+0x74,4);
        }else if(mode==2){reinterpret_cast<void(*)(float,float)>(base+0x3363c)(c.pitch,c.time);
        }else{std::memcpy(base+0x2c8824,&c.state.solution,12);reinterpret_cast<void(*)(float,float)>(base+0x33664)(c.pitch,c.time);std::memcpy(base+0x2c9b88,base+0x2c8824,12);}
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else if(mode==0)Q::seed_landing_candidates(c.state,c.point,c.radius);
    else if(mode==1)Q::rank_landing_candidates(c.state,c.score,c.parameters);
    else Q::keep_landing_solution(c.state.solution,c.pitch,c.time);
    const auto after=_mm_getcsr();_mm_setcsr(old);offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
