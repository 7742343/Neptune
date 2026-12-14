#pragma once
#include "../ui_render/ui_render.hpp"
namespace neptune::ui::overlays {
struct Metrics {
    void* user;
    float(*line)(void*,float,const char16_t*,std::uint64_t,float*);
};
Metrics geometry_metrics(GeometryBinding&);
void popup(const Popup&,const Theme&,const Drawing&); // 77CE0.
void palette(std::int32_t selected,Point,const Theme&,const Drawing&); // 7845C.
void hint(const Window&,const char16_t*,Point,const Theme&,const Drawing&,const Metrics&); // 78ECC.
void cursor(Point,bool animated,const Theme&,const Drawing&); // 792A4.
void post_draw(const Window&,bool animated_cursor,const Theme&,const Drawing&,const Metrics&); // 9D054.
}
