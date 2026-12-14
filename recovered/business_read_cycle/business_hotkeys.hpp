#pragma once
#include "../config_defaults/config_defaults.hpp"
#include "../notifications/notifications.hpp"
#include "../ui_interaction/ui_interaction.hpp"
namespace neptune::business_read_cycle {
struct BusinessHotkeyState {
    std::uint8_t battle_mode{},esp_hidden{}; //2A75A4/2A75A6
    std::uint8_t aim_enabled{1},vehicle_enabled{1}; //20AD58/20AD59
    std::uint8_t team_aim{},rank_menu{}; //2A75CE/2A75D0
    std::uint8_t export_requested{},render_model{}; //2A49C3/2A49C4
    // battle, ESP, vehicle, aim, trigger, equipment, inventory, attachment,
    // team aim, rank, throwable aim, raycast throwable aim, in original order.
    std::array<std::uint8_t,12> held{};
    std::uint8_t export_held{},render_held{}; //2A75D4/2A75D5
    std::uint64_t render_released_at{}; //2A7910
    const char16_t* last_message{}; //2A75C0, stable local literal
};
struct BusinessHotkeyInputs {
    const std::uint8_t& menu_visible; //2E8204, live render/hotkey owner
    const std::uint8_t& diagnostic; //28EFF1
    const std::uint8_t& rank_blocked; //287681
    const std::int32_t& language; //28EFF4
    const std::int64_t& now; //2876B0
};
// Complete 47B24. Uses the existing combined input implementation and real
// notification queue. It is distinct from A461C menu/exit hotkeys.
void business_hotkeys(BusinessHotkeyState&,config::Storage&,ui::interaction::Keys&,
                      const BusinessHotkeyInputs&,notifications::View,const notifications::MemoryApi&);
}
