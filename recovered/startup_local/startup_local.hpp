#pragma once
#include "../config_defaults/config_storage.hpp"
#include "../menu_settings/menu_settings.hpp"
#include "../render_options/render_options.hpp"
#include "../startup_core/startup_core.hpp"
#include <string>
#include <vector>

namespace neptune::startup_local {
using LanguageNames=std::array<const char16_t*,13>;
struct LanguageApi {
    void* user;
    bool(*preferred)(void*,std::uint32_t,std::uint32_t*,char16_t*,std::uint32_t*);
};
// CDC9..CE9E. The multi-string comparison is the original case-sensitive
// wcsncmp(...,2), with '-' or NUL required as the third UTF-16 code unit.
std::uint32_t preferred_language(const char16_t*) noexcept;
std::uint32_t query_preferred_language(const LanguageApi&);
// CE9E..D647, restricted to language/selection state. Existing requested
// values are not synthesized here; A471C synchronizes them at render rebuild.
void initialize_choices(settings::State&,LanguageNames&,std::uint32_t preferred);
void load_choices(settings::State&,const recovered::StartupEnvironment&); // D64C..D7B3
void load_render_options(render_options::State&,std::uint8_t& producer_mode,
                         const recovered::StartupEnvironment&); // E133..E2D0 fields

struct FontSystem {
    void* user;
    bool(*attributes)(void*,const char*,std::uint64_t* size,std::uint64_t* write_time);
    std::uint32_t(*temp_path)(void*,std::uint32_t,char*);
    std::int32_t(*fonts_path)(void*,char16_t*); // SHGetFolderPathW(CSIDL_FONTS)
    bool(*exists)(void*,const void*,bool wide);
};
enum class FontSource : std::uint32_t { none,cache,compressed,system,packaged };
enum class FontStatus : std::uint32_t {
    ready=0,
    system_path_missing=0xfee8,
    system_read_failed=0xfece
};
struct Font {
    std::vector<std::uint8_t> bytes;
    FontSource source=FontSource::none;
};
// DFC6..E00B and E075..E0C8. The latter is invoked only once a system font
// path exists, preserving the original state on the earlier FEE8 failure.
void apply_fallback_names(settings::State&,LanguageNames&);
void select_fallback_language(settings::State&);
// DCED..E103. Requires fresh Font storage, original initialized choices, and
// real file APIs. Cache-write failure does not discard a usable font. Returned
// failure identifies the original message/CAA4 caller boundary, not success.
// The offline package can supply the original decoded font instead of a
// server download. Existing runtime cache/compressed font still takes priority;
// the original system-font fallback is retained if no packaged font is given.
FontStatus load_font(Font&,settings::State&,LanguageNames&,const std::string& data_directory,
                     const config::FileApi&,const FontSystem&,startup_core::ByteView packaged_font={});
LanguageApi windows_language_api() noexcept;
FontSystem windows_font_system() noexcept;
}
