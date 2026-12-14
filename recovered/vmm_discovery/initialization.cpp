#include "initialization_flow.hpp"
#include "session_discovery.hpp"
#include "date_formatter.hpp"

namespace neptune::vmm_discovery {
namespace {
struct NativeStages {
    InitializationView v;
    InitializationState& s;
    const InitializationEnvironment& e;
    Memory memory()const{return {v.handle,v.pid,e.discovery.memory.read};}
    KeyboardEnvironment calls()const{auto env=e.discovery;env.memory=memory();return env;}
    KeyboardState state(unsigned index)const{
        const auto& t=s.timestamps[index];
        return {detail::signed_word(s.shared.build),v.mixing_word,s.session_base,
            {t.unknown[0],t.unknown[1]},{t.reported[0],t.reported[1]},s.cache_enabled};
    }
    void save(unsigned index,const KeyboardState& value){
        auto& t=s.timestamps[index];
        std::memcpy(t.unknown,value.unknown_timestamp,sizeof(t.unknown));
        std::memcpy(t.reported,value.reported_timestamp,sizeof(t.reported));
    }
    std::int32_t shared(){return read_shared_data(s.shared,memory(),e.discovery.registry);}
    void date(std::uint64_t time,char* output){format_startup_time(time,output);}
    bool session(){return discover_user_session(s.session_base,s.session_id,s.cache_enabled!=0,calls());}
    bool keyboard(){auto st=state(0);const auto ok=discover_keyboard_bitmap(v.keyboard,st,calls());save(0,st);return ok;}
    bool cursor(){auto st=state(1);const auto ok=discover_cursor_position(v.cursor,st,{calls(),e.log_cursor});save(1,st);return ok;}
    bool display(){
        auto st=state(2);auto& d=v.display;
        const auto ok=discover_display(d.root_address,d.first_offset,d.optional_offset,d.rectangle_offset,st,{calls(),e.log_display});
        save(2,st);return ok;
    }
    bool scatter(){return memory::initialize(&v.scatter,v.handle,v.pid,0x101,e.scatter);}
    bool rectangle(){
        v.display.handle=reinterpret_cast<void*>(v.handle);v.display.pid=v.pid;
        return display::read_rectangle(v.rectangle,v.display,e.rectangle_read);
    }
};
}
std::int32_t initialize(InitializationView view,InitializationState& state,const InitializationEnvironment& env){
    NativeStages stages{view,state,env};return detail::initialize_flow(view,state,env,stages);
}
}
