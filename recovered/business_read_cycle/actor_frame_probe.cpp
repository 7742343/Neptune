// Verification-only adapter. Reuses the frozen complete actor draw fixture.
#include "actor_draw_probe.cpp"
#include "actor_frame.hpp"
#include <cstdio>
#include <windows.h>
namespace {
LONG CALLBACK frame_exception(EXCEPTION_POINTERS* e){
    if(e->ExceptionRecord->ExceptionCode==0xc0000005u){const auto* c=e->ContextRecord;std::fprintf(stderr,"frame exception %08lx rip=%llx rsp=%llx rcx=%llx rdx=%llx rax=%llx access=%llu address=%llx\n",e->ExceptionRecord->ExceptionCode,static_cast<unsigned long long>(c->Rip),static_cast<unsigned long long>(c->Rsp),static_cast<unsigned long long>(c->Rcx),static_cast<unsigned long long>(c->Rdx),static_cast<unsigned long long>(c->Rax),static_cast<unsigned long long>(e->ExceptionRecord->ExceptionInformation[0]),static_cast<unsigned long long>(e->ExceptionRecord->ExceptionInformation[1]));std::fflush(stderr);}
    return EXCEPTION_CONTINUE_SEARCH;
}
}
extern "C" __declspec(dllexport) void actor_frame_diagnostics(){AddVectoredExceptionHandler(1,frame_exception);}
namespace {
struct FrameContext {
    Context c;
    neptune::ui::interaction::Keys keys{};std::array<std::int16_t,256> async{};
    std::array<Q::Actor,64> buckets{};std::uint8_t suppress{},valid{};
    std::vector<std::int32_t> events;
    void schema(){
        c.schema();
#define F(r,v) c.fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a64f8,c.frame.entity.immediate);F(0x291b97,suppress);F(0x2c3e94,valid);F(0x2a6fd8,c.actor_table.buckets);
        F(0x5eafd0,keys.samples);F(0x5eb0d0,keys.stable);
#undef F
        c.fields.push_back({P+0x120000,sizeof(buckets),&buckets});c.fields.push_back({P+0x150000,sizeof(async),&async});
    }
    void setup(){c.setup();c.relocate(c.actor_table.buckets);c.relocate(c.actor.next);for(auto& a:buckets)c.relocate(a.next);}
};
thread_local FrameContext* active_frame=nullptr;
std::int16_t key(void* user,std::int32_t index){auto& c=*static_cast<FrameContext*>(user);c.events.push_back(index);return c.async[index];}
extern "C" std::int16_t frame_original_async(std::int32_t index){return key(active_frame,index);}
}
// Save Win64 nonvolatile state, provide shadow space, and recreate only the
// incoming flags/RAX at 5A59B. The stage has its own 32-byte shadow space;
// test image 5A9F2 is ADD RSP,32 / RET, outside the measured range.
extern "C" void frame_original_stage(void*);
asm(".text\n.globl frame_original_stage\nframe_original_stage:\n"
    "push %rbx\npush %rbp\npush %rsi\npush %rdi\npush %r12\npush %r13\npush %r14\npush %r15\nsub $208,%rsp\n"
    "movdqu %xmm6,32(%rsp)\nmovdqu %xmm7,48(%rsp)\nmovdqu %xmm8,64(%rsp)\nmovdqu %xmm9,80(%rsp)\n"
    "movdqu %xmm10,96(%rsp)\nmovdqu %xmm11,112(%rsp)\nmovdqu %xmm12,128(%rsp)\nmovdqu %xmm13,144(%rsp)\nmovdqu %xmm14,160(%rsp)\nmovdqu %xmm15,176(%rsp)\n"
    "lea 0x5a59b(%rcx),%r11\ncall frame_stage_enter\n"
    "movdqu 32(%rsp),%xmm6\nmovdqu 48(%rsp),%xmm7\nmovdqu 64(%rsp),%xmm8\nmovdqu 80(%rsp),%xmm9\n"
    "movdqu 96(%rsp),%xmm10\nmovdqu 112(%rsp),%xmm11\nmovdqu 128(%rsp),%xmm12\nmovdqu 144(%rsp),%xmm13\nmovdqu 160(%rsp),%xmm14\nmovdqu 176(%rsp),%xmm15\n"
    "add $208,%rsp\npop %r15\npop %r14\npop %r13\npop %r12\npop %rdi\npop %rsi\npop %rbp\npop %rbx\nret\n"
    "frame_stage_enter:\nsub $32,%rsp\nxor %eax,%eax\ncmpb %al,0x2a60f1(%rcx)\njmp *%r11\n");
extern "C" __declspec(dllexport) unsigned actor_frame_schema(std::uint64_t* out){auto f=std::make_unique<FrameContext>();f->schema();unsigned i=0,offset=0;for(auto& field:f->c.fields){out[i++]=field.address;out[i++]=field.size;out[i++]=offset;offset+=field.size;}return static_cast<unsigned>(f->c.fields.size());}
extern "C" __declspec(dllexport) void actor_frame_probe(unsigned,std::uint8_t* packet,std::uint8_t* output,void* image,void* first,void* second,void* const* apis,unsigned csr){
    auto storage=std::make_unique<FrameContext>();auto& f=*storage;auto& c=f.c;f.schema();std::size_t offset=0;for(auto& field:c.fields){std::memcpy(field.data,packet+offset,field.size);offset+=field.size;}f.setup();c.draw.fill(0xa5);
    neptune::draw::Writer writer{c.draw.data(),c.draw.data()+c.draw.size(),nullptr};writer.advance=&writer.cursor;
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);for(auto& field:c.fields)if(field.address>=B&&field.address<B+0x1000000)std::memcpy(base+field.address-B,field.data,field.size);
        const auto write=[&](unsigned r,const void* source,std::size_t n){std::memcpy(base+r,source,n);};
        write(0x2e7f80,&writer.cursor,8);write(0x2e7f88,&writer.end,8);auto* cursor=base+0x2e7f80;write(0x2e7f90,&cursor,8);base[0x2e8200]=0;
        auto* async=&frame_original_async;write(0x10b620,&async,8);active_frame=&f;frame_original_stage(image);active_frame=nullptr;
        for(auto& field:c.fields)if(field.address>=B&&field.address<B+0x1000000)std::memcpy(field.data,base+field.address-B,field.size);
        std::memcpy(&writer.cursor,base+0x2e7f80,8);
    }else{
        const neptune::object_catalog::Remote remote{0,0,remote_read,fail};const neptune::object_catalog::Memory memory{nullptr,allocate,reallocate};
        Q::ItemDrawContext common{c.frame,c.tasks.selected,c.references,c.spatial,c.clusters,c.catalog,remote,memory,c.options,c.projection,c.camera,c.metrics,c.selected,c.display,c.hotkeys,c.bones,c.items,writer};
        c.scenes.scenes={first,second};G::OcclusionApi engine{reinterpret_cast<G::Occluded>(apis[0]),reinterpret_cast<G::OccludedPacket>(apis[1]),reinterpret_cast<G::OccludedPacket>(apis[2]),reinterpret_cast<G::OccludedPacket>(apis[3])};
        G::OcclusionContext geometry{c.publication,c.tasks.world.valid,c.scenes,engine};Q::ActorVisibilityContext visibility{c.projection,c.derived,c.camera,c.metrics,c.view.origin,geometry};
        neptune::web_radar_producer::Context radar{c.radar_state,c.radar,c.actor_table,c.frame,c.tasks,c.object_tasks,c.identities,c.tracked,c.options,c.actors.selected_identity,c.bounds,c.sharing,c.peers};
        Q::ActorDrawContext drawing{common,visibility,radar,c.actors,c.motion,c.object,c.view,c.state,c.aim,c.fonts,c.blocked,c.ticks,c.divisor,c.center_x,c.center_y};
        f.keys.user=&f;f.keys.async_state=key;Q::ActorFrameContext context{drawing,c.actor_table,f.keys,f.suppress,f.valid};Q::draw_actor_frame(context);
    }
    _mm_setcsr(old);const auto size=static_cast<std::uint32_t>(writer.cursor-c.draw.data()),events=static_cast<std::uint32_t>(f.events.size());std::memcpy(output,&size,4);std::memcpy(output+4,&events,4);std::memcpy(output+8,c.draw.data(),size);if(events)std::memcpy(output+8+size,f.events.data(),events*4);
    c.normalize();offset=0;for(auto& field:c.fields){std::memcpy(packet+offset,field.data,field.size);offset+=field.size;}
}

