#include "business_hotkeys.hpp"
#include <bit>
#include <cstring>
namespace neptune::business_read_cycle {
namespace {
struct Message {const char16_t* chinese;const char16_t* english;};
constexpr Message messages[12][2]={
    {{u"战斗模式已开启",u"BattleMode Enabled"},{u"战斗模式已关闭",u"BattleMode Disabled"}},
    {{u"透视已关闭",u"Esp Off"},{u"透视已开启",u"Esp On"}},
    {{u"载具透视已开启",u"Vehicle Esp On"},{u"载具透视已关闭",u"Vehicle Esp Off"}},
    {{u"自瞄已开启",u"Aimbot On"},{u"自瞄已关闭",u"Aimbot Off"}},
    {{u"自动扳机已开启",u"TriggerShot On"},{u"自动扳机已关闭",u"TriggerShot Off"}},
    {{u"智能装备已开启",u"Smart Equipment On"},{u"智能装备已关闭",u"Smart Equipment Off"}},
    {{u"智能物资已开启",u"Smart Inventory On"},{u"智能物资已关闭",u"Smart Inventory Off"}},
    {{u"智能配件已开启",u"Smart Attachment On"},{u"智能配件已关闭",u"Smart Attachment Off"}},
    {{u"队友自瞄已开启",u"Team Aimbot On"},{u"队友自瞄已关闭",u"Team Aimbot Off"}},
    {{u"全局战绩菜单已开启",u"AllRank On"},{u"全局战绩菜单已关闭",u"AllRank Off"}},
    {{u"投掷物自瞄已开启",u"Throwable Aimbot On"},{u"投掷物自瞄已关闭",u"Throwable Aimbot Off"}},
    {{u"Raycast投掷物自瞄已开启",u"Raycast Throwable Aimbot On"},{u"Raycast投掷物自瞄已关闭",u"Raycast Throwable Aimbot Off"}}
};
constexpr std::uint32_t key_rvas[]{0x2a61b6,0x2a61b2,0x2a61b4,0x2a60e0,0x2a61a2,0x2a627e,0x2a6288,0x2a628c,0x2a60e2,0x2a621a,0x2a614e,0x2a615c};
}
void business_hotkeys(BusinessHotkeyState& s,config::Storage& options,ui::interaction::Keys& keys,
                      const BusinessHotkeyInputs& input,notifications::View queue,const notifications::MemoryApi& memory){
    if(input.menu_visible)return;
    auto notify=[&](Message m){s.last_message=input.language?m.english:m.chinese;notifications::push(queue,memory,s.last_message,nullptr);};
    std::uint8_t* values[]{&s.battle_mode,&s.esp_hidden,&s.vehicle_enabled,&s.aim_enabled,options.at(0x2a61a0),options.at(0x2a627c),options.at(0x2a6287),options.at(0x2a628a),&s.team_aim,&s.rank_menu,options.at(0x2a614c),options.at(0x2a615a)};
    for(unsigned i=0;i<12;++i){
        std::int16_t key;std::memcpy(&key,options.at(key_rvas[i]),2);
        if(!ui::interaction::combined_key(keys,key)){s.held[i]=0;continue;}
        if(s.held[i])continue;
        if(i==9&&input.rank_blocked)*values[i]=0;
        else {const bool old=*values[i]!=0;*values[i]=!old;notify(messages[i][old]);}
        s.held[i]=1;
    }
    if(!input.diagnostic)return;
    if(!ui::interaction::combined_key(keys,0xa3))s.export_held=0;
    else if(!s.export_held&&!s.export_requested&&s.render_model){
        s.export_requested=1;notify({u"目标模型正在导出...",u"Target Module Exporting..."});s.export_held=1;
    }
    if(!ui::interaction::combined_key(keys,0xa5)){s.render_released_at=std::bit_cast<std::uint64_t>(input.now);s.render_held=0;}
    else if(!s.render_held&&std::bit_cast<std::int64_t>(std::bit_cast<std::uint64_t>(input.now)-s.render_released_at)>1000){
        const bool old=s.render_model!=0;s.render_model=!old;
        notify(old?Message{u"绘制目标模型已关闭...",u"Render Target Module Off..."}:Message{u"绘制目标模型已开启...",u"Render Target Module On..."});s.render_held=1;
    }
}
}
