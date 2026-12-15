#include "config_binding.hpp"
#include "menu_text.hpp"
#include "../render_selection/original_data.hpp"
#include <algorithm>
#include <iterator>

namespace neptune::ui::menu {
namespace {
using render_selection::original_languages;
using render_selection::original_themes;
static_assert(std::size(text::labels_1a2740) == original_languages.size());
static_assert(std::size(text::labels_1a3920) == original_languages.size());
static_assert(std::size(text::labels_1a3b70) == original_languages.size());

bool valid_row(const settings::Choice& choice, std::size_t index, std::size_t capacity) noexcept {
    if (choice.count <= 0) return false;
    const auto count = static_cast<std::size_t>(choice.count);
    return count <= capacity && index < count;
}
}

std::optional<AppearancePreview> preview_appearance(const settings::State& state,
    std::size_t language, std::size_t style) noexcept {
    if (!valid_row(state.language, language, state.language_map.size()) ||
        !valid_row(state.style, style, original_themes.size())) return std::nullopt;

    const auto id = static_cast<std::size_t>(state.language_map[language]);
    if (id >= original_languages.size() || id >= state.fallback_supported.size() ||
        (state.fallback_font && !state.fallback_supported[id])) return std::nullopt;

    const auto& theme = original_themes[style];
    AppearancePreview result{text::labels_1a2740[id], text::labels_1a3920[id],
        text::labels_1a3b70[id], original_languages[id], id == 0 ? theme.native : theme.fallback, {}};
    static_assert(std::size(original_themes[0].colors) == std::tuple_size_v<decltype(result.colors)>);
    std::copy_n(theme.colors, result.colors.size(), result.colors.begin());
    return result;
}

bool request_appearance(settings::State& state, std::size_t language, std::size_t style) noexcept {
    if (!preview_appearance(state, language, style)) return false;
    state.language.requested = static_cast<std::uint16_t>(language);
    state.style.requested = static_cast<std::uint16_t>(style);
    return true;
}
}
