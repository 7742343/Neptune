#include "menu_settings.hpp"
#include "settings_labels.hpp"
#include "../ui_render/key_names.hpp"
namespace neptune::settings {
bool invalid_hotkey(std::uint16_t key) noexcept {
    return (key<=0x20 && ((UINT64_C(0x10007227e)>>key)&1)!=0)
        || (key&0x8000)!=0 || std::uint16_t(key-0xa0)<=2 || key==0xa4;
}
namespace {
void change_key(KeyChoice& key,std::uint8_t& changed,const char* value_name,
                const char16_t* message,const State& state,const Environment& env){
    if(key.current==key.requested)return;
    if(invalid_hotkey(key.requested)){
        const std::uint64_t args[]{reinterpret_cast<std::uint64_t>(ui::key_name(std::uint32_t(std::int16_t(key.requested))))};
        if(state.popup_notifications)env.popup(env.user,0,message,args);
        else env.toast(env.user,message,args);
        key.requested=key.current;
    }else{
        key.current=key.requested;
        env.write_registry(env.user,value_name,&key.current,2);
        changed=1;
    }
}
}
bool update(State& state,Controls controls,display::Producer& producer,
            object_names::Cache& mode1,object_names::Cache& mode2,
            const font::RasterMemory& memory,const Environment& env){
    if(state.language.current!=state.language.requested){
        if(!state.fallback_font || state.fallback_supported[state.language_map[state.language.requested]]){
            state.language.current=state.language.requested;
            env.write_registry(env.user,"lang_index_v5",&state.language.current,2);
            if(state.producer_mode==2){display::stop(producer,env.threads);state.producer_mode=0;}
            if(state.mode==1)object_names::reset(mode1,object_names::Variant::mode1,memory);
            else if(state.mode==2)object_names::reset(mode2,object_names::Variant::mode2,memory);
            return true;
        }
        state.language.requested=state.language.current;
        env.popup(env.user,0,labels::language_unavailable[state.language_id],nullptr);
    }
    if(state.style.current!=state.style.requested){
        state.style.current=state.style.requested;
        env.write_registry(env.user,"menu_style_index",&state.style.current,2);
        return true;
    }
    change_key(state.menu_key,controls.menu_changed,"menu_hotkey",labels::invalid_menu_key[state.language_id],state,env);
    change_key(state.exit_key,controls.exit_changed,"exit_hotkey",labels::invalid_exit_key[state.language_id],state,env);
    if(!state.force_rebuild)return false;
    state.force_rebuild=0;
    return true;
}
void* menu_field(State& s,std::uint32_t rva,std::size_t width) noexcept {
    if(width>2)return nullptr;
    switch(rva){
        case 0x2e82a4:return &s.language.count;
        case 0x2e82a8:return &s.language.requested;
        case 0x2e82ac:return &s.menu_key.requested;
        case 0x2e82b0:return &s.exit_key.requested;
        case 0x2e8680:return &s.style.count;
        case 0x2e8684:return &s.style.requested;
        default:return nullptr;
    }
}
}
