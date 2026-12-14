// Isolated test ABI. This file is never linked into the production application.
#include "initialization_flow.hpp"
#include "date_formatter.hpp"
using namespace neptune;
using namespace neptune::vmm_discovery;
namespace {
using StageCall=std::int64_t(*)(void*,std::uint32_t,std::uint64_t*,std::uint32_t);
struct ExplicitStages {
    InitializationView v;InitializationState& s;void* user;StageCall call;
    std::int32_t shared(){
        std::uint64_t w[]={s.shared.build,s.shared.feature_2e8,s.shared.boot_id,s.shared.startup_time,s.shared.cache_valid};
        const auto result=call(user,0,w,5);
        s.shared={static_cast<std::uint32_t>(w[0]),static_cast<std::uint32_t>(w[1]),static_cast<std::uint32_t>(w[2]),w[3],static_cast<std::uint8_t>(w[4])};
        return static_cast<std::int32_t>(result);
    }
    void date(std::uint64_t value,char*){call(user,1,&value,1);}
    bool discover(unsigned kind,std::uint64_t& out){
        std::uint64_t w[]={v.pid,s.cache_enabled,s.session_id,out,
            static_cast<std::uint32_t>(v.display.first_offset),static_cast<std::uint32_t>(v.display.optional_offset),
            static_cast<std::uint32_t>(v.display.rectangle_offset)};
        const auto result=call(user,kind,w,7);out=w[3];
        if(kind==5){v.display.first_offset=detail::signed_word(static_cast<std::uint32_t>(w[4]));
            v.display.optional_offset=detail::signed_word(static_cast<std::uint32_t>(w[5]));
            v.display.rectangle_offset=detail::signed_word(static_cast<std::uint32_t>(w[6]));}
        return result!=0;
    }
    bool session(){return discover(2,s.session_base);}
    bool keyboard(){return discover(3,v.keyboard);}
    bool cursor(){return discover(4,v.cursor);}
    bool display(){return discover(5,v.display.root_address);}
    bool scatter(){
        std::uint64_t w[]={v.handle,v.pid,0x101,v.scatter.handle,v.scatter.kind,v.scatter.requested_kind};
        const auto result=call(user,6,w,6);
        v.scatter={w[3],static_cast<std::uint32_t>(w[4]),static_cast<std::uint32_t>(w[5])};return result!=0;
    }
    bool rectangle(){
        std::uint64_t w[]={static_cast<std::uint32_t>(v.rectangle.left),static_cast<std::uint32_t>(v.rectangle.top),
            static_cast<std::uint32_t>(v.rectangle.right),static_cast<std::uint32_t>(v.rectangle.bottom)};
        const auto result=call(user,7,w,4);
        v.rectangle={detail::signed_word(static_cast<std::uint32_t>(w[0])),detail::signed_word(static_cast<std::uint32_t>(w[1])),
            detail::signed_word(static_cast<std::uint32_t>(w[2])),detail::signed_word(static_cast<std::uint32_t>(w[3]))};return result!=0;
    }
};
}
template<class Run>
std::int32_t run_probe(std::uint64_t* w,const char* name,Run&& run){
    memory::Handle handle=w[0];auto pid=static_cast<std::uint32_t>(w[1]);auto ready=static_cast<std::uint8_t>(w[2]);
    const auto mixing=static_cast<std::uint32_t>(w[3]);
    std::uint64_t keyboard=w[4],cursor=w[5];
    display::RectangleSource display{reinterpret_cast<void*>(handle),pid,0,w[6],detail::signed_word(static_cast<std::uint32_t>(w[7])),
        detail::signed_word(static_cast<std::uint32_t>(w[8])),detail::signed_word(static_cast<std::uint32_t>(w[9]))};
    memory::Scatter scatter{w[10],static_cast<std::uint32_t>(w[11]),static_cast<std::uint32_t>(w[12])};
    RECT rectangle{detail::signed_word(static_cast<std::uint32_t>(w[13])),detail::signed_word(static_cast<std::uint32_t>(w[14])),
        detail::signed_word(static_cast<std::uint32_t>(w[15])),detail::signed_word(static_cast<std::uint32_t>(w[16]))};
    InitializationState s;
    s.shared={static_cast<std::uint32_t>(w[17]),static_cast<std::uint32_t>(w[18]),static_cast<std::uint32_t>(w[19]),w[20],static_cast<std::uint8_t>(w[21])};
    s.system_head=w[22];s.session_base=w[23];s.session_id=static_cast<std::uint32_t>(w[24]);
    s.process_counter=static_cast<std::uint16_t>(w[25]);s.cache_enabled=static_cast<std::uint8_t>(w[26]);
    for(unsigned i=0;i<10;++i)s.offsets.fields[i]=static_cast<std::uint32_t>(w[27+i]);
    s.offsets.extra_144=static_cast<std::uint32_t>(w[37]);
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<2;++j){
        s.timestamps[i].unknown[j]=static_cast<std::uint32_t>(w[38+i*4+j]);
        s.timestamps[i].reported[j]=static_cast<std::uint32_t>(w[40+i*4+j]);
    }
    InitializationView view{handle,pid,ready,mixing,keyboard,cursor,display,scatter,rectangle,name};
    const auto result=run(view,s);
    w[0]=handle;w[1]=pid;w[2]=ready;w[4]=keyboard;w[5]=cursor;w[6]=display.root_address;
    w[7]=static_cast<std::uint32_t>(display.first_offset);w[8]=static_cast<std::uint32_t>(display.optional_offset);
    w[9]=static_cast<std::uint32_t>(display.rectangle_offset);w[10]=scatter.handle;w[11]=scatter.kind;w[12]=scatter.requested_kind;
    w[13]=static_cast<std::uint32_t>(rectangle.left);w[14]=static_cast<std::uint32_t>(rectangle.top);
    w[15]=static_cast<std::uint32_t>(rectangle.right);w[16]=static_cast<std::uint32_t>(rectangle.bottom);
    w[17]=s.shared.build;w[18]=s.shared.feature_2e8;w[19]=s.shared.boot_id;w[20]=s.shared.startup_time;w[21]=s.shared.cache_valid;
    w[22]=s.system_head;w[23]=s.session_base;w[24]=s.session_id;w[25]=s.process_counter;w[26]=s.cache_enabled;
    for(unsigned i=0;i<10;++i)w[27+i]=s.offsets.fields[i];
    w[37]=s.offsets.extra_144;
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<2;++j){w[38+i*4+j]=s.timestamps[i].unknown[j];w[40+i*4+j]=s.timestamps[i].reported[j];}
    return result;
}
extern "C" __declspec(dllexport) std::int32_t initialization_control_probe(
    std::uint64_t* w,const char* name,Read read,ProcessInformation information,
    const recovered::StartupEnvironment* registry,decltype(&GetCurrentProcessId) self,
    decltype(&Sleep) sleep,std::int32_t(*config)(memory::Handle,std::uint64_t,std::uint64_t),
    void* user,StageCall call){
    InitializationEnvironment e{};e.discovery.memory={w[0],static_cast<std::uint32_t>(w[1]),read};e.discovery.registry=*registry;
    e.information=information;e.current_pid=self;e.sleep=sleep;e.refresh={w[0],config,nullptr,nullptr};
    return run_probe(w,name,[&](InitializationView view,InitializationState& state){
        ExplicitStages stages{view,state,user,call};return detail::initialize_flow(view,state,e,stages);
    });
}
extern "C" __declspec(dllexport) std::int32_t initialization_native_probe(
    std::uint64_t* w,const char* name,const InitializationEnvironment* environment){
    return run_probe(w,name,[&](InitializationView view,InitializationState& state){return initialize(view,state,*environment);});
}
extern "C" __declspec(dllexport) std::uint32_t process_session_probe(unsigned kind,
    std::uint64_t process,const KernelOffsets* offsets,const Memory* memory){
    return kind?read_session_id(process,*offsets,*memory):read_session_flags(process,*offsets,*memory);
}
extern "C" __declspec(dllexport) char* startup_date_probe(std::uint64_t time,char* output){return format_startup_time(time,output);}
