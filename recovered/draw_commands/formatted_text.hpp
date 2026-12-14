#pragma once
#include "draw_commands.hpp"
namespace neptune::draw {
// RVA 7A800. Unlike text(), original formatted text is NOT truncated at 127
// units. The caller must provide capacity for the full formatted payload.
void formatted_text(Writer&,const Point&,std::uint32_t,std::uint32_t,std::uint32_t,float,std::uint16_t,const char16_t*,const std::uint64_t*);
}
