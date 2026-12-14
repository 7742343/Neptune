#pragma once
#include "bone_reads.hpp"
#include "business_hotkeys.hpp"
namespace neptune::business_read_cycle {
struct DisplayParameters {
    float radius; //2A7B50
    std::array<std::uint32_t,9> colors; //2A7B58..2A7B78
};
enum class DisplayRoute : std::uint32_t {list=0x570ef,battle=0x578ec,immediate=0x59258};
// [56B1E,570EF), including the original route priority. Stack-only constants
// loaded for later draw expressions are not invented persistent owners.
DisplayRoute update_display_parameters(DisplayParameters&,const config::Storage&,const ObjectState&,
                                      const ProjectionState&,const render_metrics::State&,
                                      const BusinessHotkeyState&,const frame_reads::Entity&);
}
