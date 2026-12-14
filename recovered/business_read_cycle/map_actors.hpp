#pragma once
#include "actor_draw.hpp"
namespace neptune::business_read_cycle {
struct BoundedMap {
    draw::Point position,world_origin,world_per_pixel,size; //2C3F48..64
    float scale;std::uint32_t retained;draw::Point selected; //2C3F68..74
};
struct WholeMap {
    draw::Point position,world_per_pixel;float scale;std::uint32_t retained;draw::Point selected; //2C3F78..94
};
struct MapDrawState {
    float base_small,base_large; //2C3F08/0C
    draw::Point primary_size,secondary_size,secondary_inner,dormant_size; //2C3F10..2C
    float bounded_font,bounded_line,whole_font,whole_line; //2C3F30..3C
    draw::Point primary_inner; //2C3F40/44
    BoundedMap bounded;WholeMap whole;
};
static_assert(sizeof(MapDrawState)==0x90&&offsetof(MapDrawState,bounded)==0x40&&offsetof(MapDrawState,whole)==0x70);
struct MapActorContext {ActorDrawContext& drawing;MapDrawState& state;};
bool clip_map_segment(draw::Point&,draw::Point&,const draw::Point&,const draw::Point&); //2EA8
bool map_contains(const draw::Point&,const draw::Point&,const draw::Point&); //74A18
using MapLandmark=std::array<float,3>;
const MapLandmark* map_landmarks(std::int32_t kind,std::uint8_t& count); //53EE4,unknown kind retains count
void draw_bounded_dormant_actor(Actor&,MapActorContext&); //33154
void draw_whole_dormant_actor(Actor&,MapActorContext&); //33264
void draw_bounded_actor(Actor&,MapActorContext&); //3833C/33254
void draw_whole_actor(Actor&,MapActorContext&); //388A4/3331C
}
