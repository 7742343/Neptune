#pragma once
#include "actor_draw.hpp"
namespace neptune::business_read_cycle {
// Exact [2C3EB8,2C3F08) local owner. Only three colors are written; the
// fourth color slot and padding retain their original bytes.
struct ActorWarningState {
    std::array<std::uint32_t,4> colors;
    std::array<std::uint32_t,3> backgrounds;
    std::array<std::uint8_t,4> outside;
    std::int32_t count;
    float font,line,icon,radius,diameter,gap,minor_gap;
    std::uint8_t chinese;std::array<std::uint8_t,3> retained;
    float outside_width,aimed_width,suffix_width;
};
static_assert(sizeof(ActorWarningState)==0x50 && offsetof(ActorWarningState,count)==0x20 && offsetof(ActorWarningState,font)==0x24);
struct ActorWarningContext {
    ActorDrawContext& drawing;
    business::ActorTable& actors;
    ActorWarningState& state;
    const float& font_size; //2C3EB0, prepared by the preceding overlay stage
};
void collect_outside_warning(Actor&,ActorWarningContext&); //3300C
void collect_aimed_warning(Actor&,ActorWarningContext&); //330AC
void draw_actor_warnings(ActorWarningContext&); //[5ACB0,5B05D)
}
