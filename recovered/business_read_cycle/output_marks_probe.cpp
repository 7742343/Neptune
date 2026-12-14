#include "output_marks.hpp"
#include <memory>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    neptune::frame_results::Outputs camera{};neptune::business::FrameEntry entry{};Q::ObjectState object{};
    neptune::config::Storage options{};neptune::render_metrics::State metrics{};Q::DisplayParameters display{};
    float center_x{},center_y{};Q::Actor selected{};
    std::array<std::uint8_t,1024> commands{};unsigned capacity{},draw_size{};
    alignas(16) std::array<std::uint8_t,0x7000> locals{};std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x28769d,camera.detail_enabled);F(0x2a66c0,entry.ready_snapshot);F(0x2a6558,entry.ready);F(0x287687,entry.block_b);F(0x2a6fe0,entry.selected);
        F(0x2a6559,object.previous_config);F(0x2a66c1,object.current_results);F(0x2a60e0,options.values);F(0x2e8e68,metrics);F(0x2a7b50,display.radius);F(0x2876a0,center_x);F(0x2876a4,center_y);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,capacity);F(4,draw_size);F(0x1000,selected);F(0x2000,commands);
#undef F
    }
};
}
extern "C" void output_marks_original(void*,void*);
asm(".text\n.globl output_marks_original\noutput_marks_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nxor %r11d,%r11d\nlea 0x66bbf(%rcx),%rax\ncall output_marks_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "output_marks_enter:\nsub $64,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned output_marks_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,off=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=off;off+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned output_marks_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto p=std::make_unique<Context>();auto& c=*p;c.schema();std::size_t off=0;for(auto& f:c.fields){std::memcpy(f.data,packet+off,f.size);off+=f.size;}
    if(c.entry.selected)c.entry.selected=&c.selected;
    neptune::draw::Writer writer{c.commands.data(),c.commands.data()+c.capacity,nullptr};writer.advance=&writer.cursor;
    const auto before=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* b=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(b+f.address-B,f.data,f.size);
        const auto put=[&](unsigned r,const auto& v){std::memcpy(b+r,&v,sizeof(v));};put(0x2e7f80,writer.cursor);put(0x2e7f88,writer.end);put(0x2e7f90,b+0x2e7f80);
        auto* rbp=c.locals.data()+0x100;const float hundred=100,one=1;std::memcpy(rbp-0x80,&hundred,4);std::memcpy(rbp-0x7c,&one,4);
        output_marks_original(image,rbp);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,b+f.address-B,f.size);std::memcpy(&writer.cursor,b+0x2e7f80,8);
    }else{Q::OutputMarksContext context{c.camera,c.entry,c.object,c.options,c.metrics,c.display,c.center_x,c.center_y,writer};Q::draw_output_marks(context);}
    const auto after=_mm_getcsr();_mm_setcsr(before);c.draw_size=static_cast<unsigned>(writer.cursor-c.commands.data());if(c.entry.selected)c.entry.selected=reinterpret_cast<Q::Actor*>(P+0x1000);
    off=0;for(auto& f:c.fields){std::memcpy(packet+off,f.data,f.size);off+=f.size;}return after;
}
