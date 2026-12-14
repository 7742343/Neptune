#include "runtime_hotkeys.hpp"
#include <cstring>
namespace neptune::hotkeys {
namespace {
bool after_exit_delay(std::uint64_t now,std::uint64_t then){
    const auto bits=now-then;std::int64_t difference;std::memcpy(&difference,&bits,8);
    return difference>3000000;
}
}
Clock windows_clock() noexcept{return {nullptr,[](void*)->std::uint64_t{return GetTickCount64();}};}
void update(settings::State& options,View state,ui::interaction::Keys& keys,
            std::uint64_t now,const Clock& clock){
    auto down=[&](std::uint16_t key){return ui::interaction::combined_key(keys,std::int16_t(key))!=0;};
    if(!options.popup_notifications){
        if(state.menu_rebinding){
            if(!down(options.menu_key.current))state.menu_rebinding=0;
        }else if(down(options.menu_key.current)){
            if(!state.menu_held){state.menu_visible=state.menu_visible==0;state.menu_held=1;}
        }else{
            if(!state.escape_blocked&&down(0x1b))state.menu_visible=0;
            state.menu_held=0;
        }
        if(state.exit_rebinding){
            if(!down(options.exit_key.current))state.exit_rebinding=0;
        }else if(!down(options.exit_key.current))state.exit_released_at=now;
        else if(after_exit_delay(now,state.exit_released_at))state.exit_requested=1;
        return;
    }
    const auto tick=clock.milliseconds(clock.user);
    if(!down(options.menu_key.current)||!state.menu_hold_started)state.menu_hold_started=tick;
    else if(tick-state.menu_hold_started>2000)options.menu_key.requested=0;
    if(!down(options.exit_key.current)||!state.exit_hold_started)state.exit_hold_started=tick;
    else if(tick-state.exit_hold_started>2000)options.exit_key.requested=0;
    if(!state.escape_blocked){
        if(!down(0x1b)||!state.escape_hold_started)state.escape_hold_started=tick;
        else if(tick-state.escape_hold_started>2000)state.escape_blocked=1;
    }
}
void update(settings::State& options,State& state,ui::interaction::Keys& keys,
            std::uint64_t now,const Clock& clock){update(options,view(state),keys,now,clock);}
}
