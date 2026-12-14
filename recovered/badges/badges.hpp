#pragma once
#include "../circles/circles.hpp"
#include "../resource_core/resource_core.hpp"
namespace neptune::geometry {
enum class DrawFailureKind : std::uint32_t {missing_texture=1,unknown_command=2};
// Required nonreturning application error route (B2278 followed by int29/7).
// It may throw in an isolated test; returning can never turn an error into success.
struct DrawFailures {void* user;void(*fail)(void*,DrawFailureKind,std::uint32_t);};
[[noreturn]] void drawing_failure(const DrawFailures&,DrawFailureKind,std::uint32_t);
const resource_core::TextureSlot& require_texture(const resource_core::TextureIndex&,const DrawFailures&,std::uint32_t);
float pixel_floor(float); // FFBF0 / 102470: ROUNDSS imm9, not truncation or nearest.
void numeric_badge(Buffers&,const font::RasterMemory&,const resource_core::TextureIndex&,const DrawFailures&,float display_scale,
                   const Point& center,float circle_size,std::uint32_t color,std::uint32_t number,float digit_size); // A1D78
}
