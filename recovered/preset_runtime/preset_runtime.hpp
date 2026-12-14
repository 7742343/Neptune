#pragma once
#include "../config_defaults/config_controller.hpp"
#include "../ui_interaction/ui_interaction.hpp"
namespace neptune::preset {
struct Latches {
    std::uint8_t ar_cycle,ar_keys[3],items_cycle,item_keys[4];
};
static_assert(sizeof(Latches)==9);
struct Notice {
    void* context;
    void(*push)(void*,const char16_t* format,const std::uint64_t* arguments);
};
// A461C inline block [A5BBA,A5E99): original keyboard edge processing and
// pending -> active preset application. Counts/indices obey the original
// controller/UI contract (AR <=3, items <=4). The enclosing frame retains
// ownership of captured-key release, configuration persistence and rendering.
void update(config::Controller&,Latches&,ui::interaction::Keys&,
            std::int16_t captured_local,std::int16_t captured_remote,
            unsigned language,const config::ControllerEnvironment&,const Notice&);
}
