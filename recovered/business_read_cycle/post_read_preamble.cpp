#include "post_read_preamble.hpp"
namespace neptune::business_read_cycle {
PostReadRoute post_read_preamble(PostReadPreambleContext& c,PostReadGate& gate){
    c.frame.selection.actor=nullptr;c.selection.selected_identity=nullptr;c.identity.selected_kind=0;
    if(c.peripheral.stable_query_value()&0x0200002cu)return PostReadRoute::finalize;
    business_hotkeys(c.hotkeys,c.options,c.keys,c.hotkey_inputs,c.notices,c.notice_memory);
    if(c.world.bounds.get().category()==20){*c.options.at(0x2a6287)=0;*c.options.at(0x2a627c)=0;}
    gate.trigger_controls=static_cast<std::uint8_t>(*c.options.at(0x2a61a0)||
        (c.frame.controls.ready_a&&((c.object.previous_config[1]&&*c.options.at(0x2a61a5))||
        (c.object.current_results[0x2a6761-0x2a66c1]&&*c.options.at(0x2a61a4)))));
    return !c.tasks.split.root||!c.frame.camera.object?PostReadRoute::no_world:PostReadRoute::object_commit;
}
}
