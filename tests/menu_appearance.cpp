#include "ui_menu/config_binding.hpp"
#include "render_selection/original_data.hpp"
#include <algorithm>
#include <iostream>
#include <limits>

namespace menu = neptune::ui::menu;
namespace data = neptune::render_selection;
using neptune::settings::State;

namespace {
bool rejected(State& state, std::size_t language, std::size_t style) {
    const auto old_language = state.language.requested;
    const auto old_style = state.style.requested;
    return !menu::preview_appearance(state, language, style) &&
           !menu::request_appearance(state, language, style) &&
           state.language.requested == old_language && state.style.requested == old_style;
}
}

int main() {
    State state{};
    if (!rejected(state, 0, 0)) return 1;
    state.language = {13, 1, 1};
    state.language_id = 1;
    state.style = {20, 3, 3};
    state.language_map = data::original_language_map;
    for (std::size_t row = 0; row < data::original_languages.size(); ++row) {
        for (std::size_t col = 0; col < data::original_themes.size(); ++col) {
            const auto view = menu::preview_appearance(state, row, col);
            const auto& theme = data::original_themes[col];
            if (!view || view->title.empty() || view->language_label.empty() || view->style_label.empty() ||
                view->language_name != data::original_languages[row] ||
                view->style_name != (row == 0 ? theme.native : theme.fallback) ||
                !std::equal(view->colors.begin(), view->colors.end(), theme.colors) ||
                !menu::request_appearance(state, row, col) || state.language.requested != row ||
                state.style.requested != col || state.language.current != 1 ||
                state.style.current != 3 || state.language_id != 1) {
                std::cerr << "Invalid menu selection at language " << row << ", style " << col << '\n';
                return 2;
            }
        }
    }

    std::swap(state.language_map[0], state.language_map[12]);
    const auto ja = menu::preview_appearance(state, 0, 0);
    const auto zh = menu::preview_appearance(state, 12, 0);
    if (!ja || ja->title != u"言語/メニュー設定" || ja->language_name != u"日本語(ja_JP)" ||
        ja->style_name != u"Chinese Red-White" || !zh || zh->title != u"语言/菜单设置" ||
        zh->language_label != u"选择显示语言" || zh->style_label != u"选择菜单风格" ||
        zh->style_name != u"中国红-鱼肚白") return 3;

    constexpr auto max = std::numeric_limits<std::size_t>::max();
    if (!rejected(state, 13, 1) || !rejected(state, 2, 20) ||
        !rejected(state, max, 1) || !rejected(state, 2, max)) return 4;
    state.language_map[2] = -1;
    if (!rejected(state, 2, 1)) return 5;
    state.language_map[2] = 13;
    if (!rejected(state, 2, 1)) return 6;
    state.language_map[2] = 2;
    state.language.count = -1;
    if (!rejected(state, 0, 1)) return 7;
    state.language.count = 14;
    if (!rejected(state, 0, 1)) return 8;
    state.language.count = 13;
    state.style.count = 21;
    if (!rejected(state, 0, 1)) return 9;
    state.style.count = 4;
    if (!rejected(state, 0, 4)) return 10;

    state.fallback_font = 1;
    state.fallback_supported[0] = 1;
    if (!rejected(state, 0, 1) || !menu::request_appearance(state, 12, 1) ||
        state.language.requested != 12 || state.style.requested != 1) return 11;
}
