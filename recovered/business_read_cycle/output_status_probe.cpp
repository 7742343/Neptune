// Test-only contiguous original/native comparison; production never maps code.
#include "actor_draw_probe.cpp"
#include "output_status.hpp"
#include "output_status_text.hpp"
namespace {
struct StatusProbe:Context {
    Q::ActorSelectionState selection{};Q::ActorProjectionState projected{};
    Q::AimActivationState activation{};Q::AimActivationFrame frame_local{};
    Q::DirectLaunchDisplayState scratch{};Q::OutputStatusParameters parameters{};
    std::array<char,64> world_name{};std::array<std::uint8_t,48> world_entry{};
    unsigned capacity{},draw_size{};alignas(16) std::array<std::uint8_t,0x7000> locals{};
    void schema(){Context::schema();
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a70e8,selection.selected_identity);F(0x2a676c,selection.counts);F(0x2a6778,projected.offscreen);
        F(0x2a5486,identities.auxiliary_ready);F(0x20ad40,tasks.object.blocked);F(0x2a5448,object_tasks.value);
        F(0x2a5394,tasks.object.substate);F(0x2a7650,scratch.text);F(0x2a6fe0,frame.selection.actor);
        F(0x2a6ff0,actors.focused);F(0x2c3fb8,activation.outside_ticks);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0x120000,parameters);F(0x120040,frame_local);F(0x120100,world_name);
        F(0x120200,capacity);F(0x120204,draw_size);F(0x130000,draw);
#undef F
    }
    void prepare(){setup();relocate(selection.selected_identity);relocate(frame.selection.actor);relocate(actors.focused);
        auto* text=world_name.data();std::memcpy(world_entry.data()+0x20,&text,sizeof(text));
        object_tasks.bounds=reinterpret_cast<const neptune::object_task_stages::Bounds*>(world_entry.data());
    }
    void finish(){
        constexpr unsigned resources[]{0x175b78,0x175b90,0x175bb8,0x175bd0,0x175bf0,0x175c08,
            0x175c28,0x175c38,0x175c50,0x175c68,0x175c88,0x175cb8,0x175ca8,0x175ce8,
            0x175d00,0x175d18,0x175d38,0x175d48,0x175d58,0x175d68,0x175d80,0x175d90,0x175e50,0x175ea0};
        const auto label=reinterpret_cast<std::uintptr_t>(hotkeys.last_message);
        if(label&&(label<B||label>=B+0x1000000))for(const auto r:resources){const auto* s=Q::output_status_text::resource(r);
            if(std::u16string_view(hotkeys.last_message)==s){hotkeys.last_message=reinterpret_cast<const char16_t*>(B+r);break;}}
        normalize();
    }
};
}
extern "C" void output_status_original(void*,void*);
asm(".text\n.globl output_status_original\noutput_status_original:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\nmovdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "mov %rdx,%rbp\nxorps %xmm10,%xmm10\nxor %r11d,%r11d\nmovss 0x2c(%rbp),%xmm14\nlea 0x65f9c(%rcx),%rax\ncall output_status_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\nmovdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "output_status_enter:\nsub $96,%rsp\njmp *%rax\n");
extern "C" __declspec(dllexport) unsigned output_status_schema(std::uint64_t* out){auto p=std::make_unique<StatusProbe>();p->schema();unsigned i=0,offset=0;for(auto& f:p->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(p->fields.size());}
extern "C" __declspec(dllexport) unsigned output_status_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto storage=std::make_unique<StatusProbe>();auto& c=*storage;c.schema();std::size_t offset=0;
    for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.prepare();
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.capacity,nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* b=static_cast<std::uint8_t*>(image);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(b+f.address-B,f.data,f.size);
        const auto put=[&](unsigned r,const auto& v){std::memcpy(b+r,&v,sizeof(v));};
        put(0x2e7f80,writer.cursor);put(0x2e7f88,writer.end);put(0x2e7f90,b+0x2e7f80);put(0x2a7570,c.object_tasks.bounds);
        b[0x291b97]=0;b[0x2e8200]=0;
        auto* rbp=c.locals.data()+0x100;const auto local=[&](int r,const auto& v){std::memcpy(rbp+r,&v,sizeof(v));};
        local(0x6c,c.parameters.line_scale);local(-0x58,c.parameters.half);local(0x2c,c.parameters.observer_scale);
        local(-0x60,c.parameters.edge_scale);local(-0x10,c.parameters.top_margin);local(-0x54,c.parameters.top_fraction);
        local(0x66a0,c.frame_local.aim_active);local(-0x14,c.frame_local.trigger_path);
        output_status_original(image,rbp);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,b+f.address-B,f.size);
        std::memcpy(&writer.cursor,b+0x2e7f80,8);
    }else{
        neptune::web_radar_producer::Context lookup{c.radar_state,c.radar,c.actor_table,c.frame,c.tasks,c.object_tasks,c.identities,c.tracked,c.options,c.actors.selected_identity,c.bounds,c.sharing,c.peers};
        const auto language=static_cast<std::uint32_t>(c.catalog.language);
        Q::OutputStatusContext context{c.metrics,c.options,c.selection,c.projected,c.state,lookup,c.fonts,c.scratch,c.hotkeys.last_message,language,c.ticks,c.divisor,writer};
        Q::publish_output_aim(c.actors,c.aim,c.activation,c.frame_local,c.frame.time);Q::draw_output_status(context,c.parameters);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);c.draw_size=static_cast<unsigned>(writer.cursor-c.draw.data());c.finish();
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
