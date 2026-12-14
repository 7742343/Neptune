#include "preset_runtime.hpp"
namespace neptune::preset {
namespace {
int signed16(std::uint16_t n){return n<0x8000?int(n):int(n)-0x10000;}
bool pressed(std::uint16_t key,ui::interaction::Keys& keys,std::int16_t local,std::int16_t remote){
    const auto k=signed16(key);
    return (k!=local&&ui::interaction::local_key(keys,k)) ||
           (k!=remote&&ui::interaction::remote_key(keys,k));
}
template<std::size_t N>
void select(config::PresetSelection& p,const std::array<std::uint16_t,N>& keys,
            std::uint16_t count,std::uint8_t& cycle,std::uint8_t* held,
            ui::interaction::Keys& input,std::int16_t local,std::int16_t remote){
    if(!pressed(p.cycle_key,input,local,remote))cycle=0;
    else if(!cycle){p.previous=static_cast<std::uint16_t>(p.previous+1u);if(p.previous==count)p.previous=0;cycle=1;}
    for(int i=0;i<signed16(count);++i){
        if(!pressed(keys[i],input,local,remote))held[i]=0;
        else if(!held[i]){p.previous=static_cast<std::uint16_t>(i);held[i]=1;}
    }
}
}
void update(config::Controller& c,Latches& held,ui::interaction::Keys& keys,
            std::int16_t local,std::int16_t remote,unsigned language,
            const config::ControllerEnvironment& env,const Notice& notice){
    select(c.ar,c.ar_keys,c.ar_key_count,held.ar_cycle,held.ar_keys,keys,local,remote);
    select(c.items,c.item_keys,c.item_key_count,held.items_cycle,held.item_keys,keys,local,remote);
    if(c.ar.selected!=c.ar.previous){
        c.ar.selected=c.ar.previous;
        env.tables.write_registry(env.tables.context,"pubg_ar_preset_index",&c.ar.selected,2);
        config::apply(c.tables.ar[c.ar.selected]);
        const auto* fmt=language?u"Aimbot/NoRecoil Preset switched to:[%s]":u"\u81ea\u7784/\u65e0\u540e\u5ea7\u9884\u8bbe\u5df2\u5207\u6362\u4e3a:[%s]";
        const std::uint64_t argument=reinterpret_cast<std::uintptr_t>(c.ar_labels[c.ar.selected]);
        notice.push(notice.context,fmt,&argument);
    }
    if(c.items.selected!=c.items.previous){
        c.items.selected=c.items.previous;
        env.tables.write_registry(env.tables.context,"pubg_it_preset_index",&c.items.selected,2);
        config::apply(c.tables.items[c.items.selected]);
        const auto* fmt=language?u"ItemEsp Preset switched to:[%s]":u"\u7269\u54c1\u900f\u89c6\u9884\u8bbe\u5df2\u5207\u6362\u4e3a:[%s]";
        const std::uint64_t argument=reinterpret_cast<std::uintptr_t>(c.item_labels[c.items.selected]);
        notice.push(notice.context,fmt,&argument);
    }
}
}
