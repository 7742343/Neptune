#pragma once
#include <array>
#include <cstdint>

namespace neptune::settings {
struct Choice {std::int16_t count;std::uint16_t current,requested;};
struct KeyChoice {std::uint16_t current,requested;};
struct State {
    Choice language,style;
    KeyChoice menu_key,exit_key;
    std::uint8_t fallback_font,popup_notifications,force_rebuild,producer_mode,mode;
    std::uint32_t language_id;
    std::array<std::int32_t,13> language_map;
    std::array<std::uint8_t,13> fallback_supported;
};
}
