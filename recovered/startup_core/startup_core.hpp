#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// Names and ownership are reconstructed, not recovered author identifiers.
namespace neptune::startup_core {
struct ByteView { const std::uint8_t* data; std::size_t size; };
struct NlzmResult {
    bool ok = false;
    int decoder_status = -1;
    int decoder_result = -1;
    std::size_t input_consumed = 0;
    std::vector<std::uint8_t> bytes;
};
// RVA 0xc7d8: NLZM header, bounded LZMA1 decoding, optional original x86 filter.
// The underlying decoder is separately identified upstream SDK source.
NlzmResult unpack_nlzm(ByteView input);
// RVA 0xeb168. Returns original returned pointer minus input base. The state
// and processed byte count are exposed for differential testing/streaming.
std::size_t undo_x86_filter(std::uint8_t* data, std::size_t size,
                            std::uint32_t pc, std::uint32_t& state) noexcept;

// First 48 bytes of the original 104-byte font context. The trailing fields
// belong to the still-separate glyph/atlas implementation.
struct FontHeader {
    const std::uint8_t* data;
    std::uint32_t sfnt_offset;
    std::uint32_t byte_size;
    std::uint32_t cmap, head, hhea, hmtx, glyf, loca;
    std::uint16_t units_per_em;
    std::uint16_t loca_format;
    std::uint16_t horizontal_metrics;
    std::uint16_t reserved_2e;
};
static_assert(sizeof(FontHeader) == 48);
static_assert(offsetof(FontHeader, cmap) == 16);
static_assert(offsetof(FontHeader, units_per_em) == 40);
// RVA 0xa8258 uses the original CRT lower-middle binary search, including its
// deterministic choice among duplicate tags. Tags are four literal bytes.
int find_sfnt_table(FontHeader& context, const char tag[4], std::uint32_t& offset) noexcept;
// RVA 0xa8c1c. Original status -1..-13 is preserved on bounded native paths.
// -1001 explicitly denotes a bounded-view rejection where the original could
// read outside the input; it is not an invented original diagnostic.
int initialize_sfnt(FontHeader& context, std::int32_t face_index) noexcept;

// The 24-byte nepfont.tmp layout observed at RVA 0xde24..0xde74 / 0xdf34..0xdf8c.
// GetFileAttributesExA producer DD97: attr0 is the 64-bit source file size;
// attr1 is the source last-write FILETIME (DDA3..DDB9).
bool cached_font_matches(ByteView cache, std::uint64_t source_attribute_0,
                          std::uint64_t source_attribute_1, ByteView& font) noexcept;
std::vector<std::uint8_t> encode_font_cache(ByteView font,
    std::uint64_t source_attribute_0, std::uint64_t source_attribute_1);
} // namespace neptune::startup_core
