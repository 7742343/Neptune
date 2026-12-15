#pragma once
#include "../menu_settings/preferences.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace neptune::ui::menu {
// Local appearance controls only. All strings reference static menu resources.
struct AppearancePreview {
    std::u16string_view title, language_label, style_label;
    std::u16string_view language_name, style_name;
    std::array<std::uint32_t, 6> colors;
};

// Indices refer to dropdown rows. The language map determines the translation.
std::optional<AppearancePreview> preview_appearance(const settings::State& state,
    std::size_t language, std::size_t style) noexcept;

// Stage both selections together. Leave the current settings and storage alone.
bool request_appearance(settings::State& state, std::size_t language, std::size_t style) noexcept;
}
