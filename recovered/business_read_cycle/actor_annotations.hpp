#pragma once
#include "item_draw.hpp"
namespace neptune::business_read_cycle {
struct ActorTextMetrics {
    float font_normal,font_small,font_large,line_normal,line_small,line_large; //2C3E54..68
};
static_assert(sizeof(ActorTextMetrics)==24);
struct ActorAnnotationContext {
    const config::Storage& options;
    const ActorTextMetrics& text;
    BoneState& bones;
    const ItemDrawState& items;
    const std::int64_t& now;
    draw::Writer& writer;
};
void draw_actor_health(const Actor&,draw::Point,bool vertical,float length,ActorAnnotationContext&); //37884
void draw_actor_damage(Actor&,draw::Point,float scale,float height,ActorAnnotationContext&); //40554
void draw_actor_level(const Identity&,std::uint32_t,bool below,ActorAnnotationContext&); //3BD74
void draw_actor_distance(const Actor&,const Identity&,std::uint32_t,bool below,ActorAnnotationContext&); //3DE50
}
