#include "startup_local.hpp"
#include <windows.h>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace S = neptune::startup_local;
namespace fs = std::filesystem;

namespace {
struct Fixture {
    const fs::path dir = "fonts-test-" + std::to_string(GetCurrentProcessId());
    Fixture() {
        if (!fs::create_directory(dir)) throw std::runtime_error("Test directory already exists");
    }
    ~Fixture() { std::error_code ec; fs::remove_all(dir, ec); }
};

bool language_list() {
    const auto api = S::windows_language_api();
    std::uint32_t count = 0, chars = 0;
    if (!api.preferred(api.user, MUI_LANGUAGE_NAME, &count, nullptr, &chars) || chars < 2) return false;
    std::vector<char16_t> list(chars, u'!');
    auto short_size = chars - 1;
    if (api.preferred(api.user, MUI_LANGUAGE_NAME, &count, list.data(), &short_size) ||
        list.front() != u'!') return false;
    if (!api.preferred(api.user, MUI_LANGUAGE_NAME, &count, list.data(), &chars) ||
        chars != list.size() || !count || list[chars-1] || list[chars-2]) return false;
    std::uint32_t names = 0;
    for (std::size_t i = 0; i+1 < list.size(); ++i) {
        if (list[i] == 0) ++names;
    }
    return names == count;
}

bool directories(const S::FontSystem& fonts) {
    std::array<char, 32768> temp{};
    const auto n = fonts.temp_path(fonts.user, static_cast<std::uint32_t>(temp.size()), temp.data());
    if (!n || n >= temp.size() || n != std::strlen(temp.data()) || temp[n-1] != '\\') return false;
    char short_path[2]{'!', '!'};
    if (fonts.temp_path(fonts.user, 1, short_path) || short_path[0] || short_path[1] != '!') return false;
    std::array<char16_t, MAX_PATH> folder{};
    return fonts.fonts_path(fonts.user, folder.data()) == 0 && fs::is_directory(fs::path(folder.data()));
}

bool files(const S::FontSystem& fonts) {
    const Fixture fixture;
    const auto plain = fixture.dir / "font.bin", unicode = fixture.dir / u"字形.bin";
    std::ofstream(plain, std::ios::binary) << "ABC";
    std::ofstream(unicode, std::ios::binary) << "1234";
    const auto path = plain.string();
    if (!fonts.exists(fonts.user, path.c_str(), false) ||
        !fonts.exists(fonts.user, unicode.u16string().c_str(), true) ||
        fonts.exists(fonts.user, fixture.dir.u16string().c_str(), true)) return false;
    WIN32_FILE_ATTRIBUTE_DATA info{};
    std::uint64_t size = 0, timestamp = 0;
    if (!GetFileAttributesExW(plain.c_str(), GetFileExInfoStandard, &info) ||
        !fonts.attributes(fonts.user, path.c_str(), &size, &timestamp) || size != 3 ||
        std::memcmp(&timestamp, &info.ftLastWriteTime, sizeof(timestamp)) != 0) return false;
    const auto original = timestamp;
    fs::remove(plain);
    fs::remove(unicode);
    return !fonts.exists(fonts.user, path.c_str(), false) &&
           !fonts.exists(fonts.user, unicode.u16string().c_str(), true) &&
           !fonts.attributes(fonts.user, path.c_str(), &size, &timestamp) && size == 3 && timestamp == original;
}
} // namespace

int main() {
    const auto fonts = S::windows_font_system();
    if (!language_list()) { std::cerr << "Invalid preferred UI languages\n"; return 1; }
    if (!directories(fonts)) { std::cerr << "Invalid temporary or fonts directory\n"; return 2; }
    if (!files(fonts)) { std::cerr << "File metadata or existence mismatch\n"; return 3; }
}
