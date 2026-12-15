#include "startup_local.hpp"
#include <windows.h>
#include <shlobj.h>
#include <array>
#include <cstring>

namespace neptune::startup_local {
namespace {
static_assert(sizeof(wchar_t) == sizeof(char16_t));

bool preferred(void*, std::uint32_t flags, std::uint32_t* count, char16_t* list,
               std::uint32_t* size) {
    if (!count || !size || (list && !*size)) return false;
    ULONG languages = 0, chars = list ? *size : 0;
    // Keep Windows' wchar_t storage distinct from the caller's char16_t array.
    std::vector<wchar_t> buffer(chars);
    const bool ok = GetUserPreferredUILanguages(flags, &languages,
                                                list ? buffer.data() : nullptr, &chars) != 0;
    *size = chars;
    if (!ok) return false;
    if (list) {
        if (chars > buffer.size() || chars < 2 || buffer[chars-1] || buffer[chars-2]) return false;
        std::memcpy(list, buffer.data(), chars * sizeof(wchar_t));
    }
    *count = languages;
    return true;
}

bool attributes(void*, const char* path, std::uint64_t* size, std::uint64_t* write_time) {
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (!path || !size || !write_time || !GetFileAttributesExA(path, GetFileExInfoStandard, &info)
        || (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return false;
    *size = (std::uint64_t{info.nFileSizeHigh} << 32) | info.nFileSizeLow;
    *write_time = (std::uint64_t{info.ftLastWriteTime.dwHighDateTime} << 32)
                | info.ftLastWriteTime.dwLowDateTime;
    return true;
}

std::uint32_t temp_path(void*, std::uint32_t capacity, char* out) {
    if (!out || !capacity) return 0;
    const auto length = GetTempPathA(capacity, out);
    // The font cache consumer treats any nonzero response as a complete path.
    if (!length || length >= capacity) {
        out[0] = '\0';
        return 0;
    }
    return length;
}

std::int32_t fonts_path(void*, char16_t* out) {
    if (!out) return E_INVALIDARG;
    std::array<wchar_t, MAX_PATH> path{};
    const HRESULT hr = SHGetFolderPathW(nullptr, CSIDL_FONTS, nullptr, SHGFP_TYPE_CURRENT, path.data());
    if (hr == S_OK) std::memcpy(out, path.data(), sizeof(path));
    return hr;
}

bool exists(void*, const void* path, bool wide) {
    if (!path) return false;
    DWORD attrs;
    if (wide) {
        const auto* text = static_cast<const char16_t*>(path);
        const std::wstring name(text, text + std::char_traits<char16_t>::length(text));
        attrs = GetFileAttributesW(name.c_str());
    } else {
        attrs = GetFileAttributesA(static_cast<const char*>(path));
    }
    return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}
} // namespace

LanguageApi windows_language_api() noexcept { return {nullptr, preferred}; }
FontSystem windows_font_system() noexcept {
    return {nullptr, attributes, temp_path, fonts_path, exists};
}
} // namespace neptune::startup_local
