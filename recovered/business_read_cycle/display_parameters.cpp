#include "display_parameters.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T option(const config::Storage& options,std::uint32_t rva){T value;std::memcpy(&value,options.values.data()+rva-0x2a60e0,sizeof(value));return value;}
std::uint32_t color(std::uint16_t value){return 0xff000000u|(((value&31u)*255u/31u)<<16)|((((value>>5)&63u)*255u/63u)<<8)|(((value>>11)&31u)*255u/31u);}
}
DisplayRoute update_display_parameters(DisplayParameters& out,const config::Storage& options,const ObjectState& object,
                                      const ProjectionState& projection,const render_metrics::State& metrics,
                                      const BusinessHotkeyState& hotkeys,const frame_reads::Entity& entity){
    const auto selected=object.current_results[0x2a6761-0x2a66c1]?0x2a6124u:
        object.previous_config[0x2a655b-0x2a6559]?0x2a6128u:
        object.previous_config[0x2a655a-0x2a6559]?0x2a612au:0x2a6126u;
    const auto configured=_mm_cvtepi32_ps(_mm_cvtsi32_si128(option<std::int16_t>(options,selected)));
    const auto clamp=_mm_div_ss(_mm_cvtepi32_ps(_mm_cvtsi32_si128(option<std::int16_t>(options,0x2a612c))),_mm_set_ss(100.0f));
    const auto scale=_mm_div_ss(_mm_set_ss(projection.x_scale),_mm_set_ss(metrics.half_width));
    const auto radius=_mm_div_ss(_mm_mul_ss(configured,_mm_set_ss(metrics.half_height)),_mm_set_ss(100.0f));
    out.radius=_mm_cvtss_f32(_mm_mul_ss(_mm_min_ss(scale,clamp),radius));
    constexpr std::array<std::uint32_t,9> colors{0x2a626c,0x2a626e,0x2a6270,0x2a6272,0x2a6228,0x2a622a,0x2a6232,0x2a6234,0x2a623c};
    for(std::size_t i=0;i<colors.size();++i)out.colors[i]=color(option<std::uint16_t>(options,colors[i]));
    return hotkeys.battle_mode?DisplayRoute::battle:entity.immediate?DisplayRoute::immediate:DisplayRoute::list;
}
}
