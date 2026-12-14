#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace neptune::memory {struct System;}
namespace neptune::render_options {
struct State {
    std::uint8_t custom_resolution=0,edit_custom_resolution=0;
    std::array<char16_t,11> resolution{},edit_resolution{};
    std::uint16_t custom_width=0,custom_height=0;
    float aspect_scale=1;
    std::uint8_t topmost=0,edit_topmost=0,transparent=0,edit_transparent=0;
    std::uint16_t monitor=0,edit_monitor=0;
    std::uint8_t draw_fps=0,edit_draw_fps=0;
    std::int16_t fps_limit=0,edit_fps_limit=0;
    std::uint32_t maximum_frequency=0;
    std::uint8_t multi_processor=0,edit_multi_processor=0;
    std::uint32_t super_optimization=0;
    std::uint8_t edit_super_optimization=0;
};
struct Store {void* user;bool(*write)(void*,const char*,const void*,std::uint32_t);};
// The menu thread writes this word while scatter/geometry workers read it.
// Keep its original storage, with atomic accesses after publication.
std::uint32_t optimization_value(const State&) noexcept;
void set_optimization(State&,std::uint32_t) noexcept;
void bind_optimization(memory::System&,const State&) noexcept;
// Original A461C inline [A57A5,A59AA), including out-of-line rebuild branches.
// True requires the original window/resource rebuild. Invalid resolutions are
// not accepted; successful earlier writes are retained when a later option exits.
bool commit(State&,std::int32_t window_width,std::int32_t window_height,const Store&);
// Live original-menu fields; unknown ranges are not silently fabricated.
void* menu_field(State&,std::uint32_t rva,std::size_t width) noexcept;
}
