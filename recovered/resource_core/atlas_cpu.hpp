#pragma once
#include "resource_core.hpp"

namespace neptune::resource_core {

// RVA 0x2d8d60, reset at 0x7aae0: the extra 4097th word is intentional.
// Cells are 4x4 pixels, so 512x512 cells cover the 2048x2048 atlas.
class BitmapAtlasAllocator final {
public:
    static constexpr std::size_t word_count = 0x1001;
    static constexpr std::size_t byte_size = 0x8008;
    using Words = std::array<std::uint64_t, word_count>;
    explicit BitmapAtlasAllocator(FailurePolicy& failures) noexcept;
    BitmapAtlasAllocator(FailurePolicy& failures, const Words& observed_state) noexcept;
    void clear() noexcept;
    AtlasPosition reserve(std::uint16_t pixel_width, std::uint16_t pixel_height); // 0x7effc
    const Words& words() const noexcept { return words_; }
    ByteView raw_bytes() const noexcept;
private:
    FailurePolicy& failures_;
    Words words_{};
};
static_assert(sizeof(BitmapAtlasAllocator::Words) == BitmapAtlasAllocator::byte_size);

struct AtlasUvSpan { float u0, v0, u1, v1; };
struct BuiltinAtlasMetadata {
    std::array<float, 2> white_center_uv{}; // original global RVA 0x2e1d90
    std::array<AtlasUvSpan, 31> row_spans{}; // original global RVA 0x2e5040
};

// Real pixel generator from RVA 0x7eda8, using the supplied real AtlasBackend.
// Does not clear the existing allocator and does not fabricate a successful upload.
BuiltinAtlasMetadata load_builtin_atlas_pixels(AtlasBackend& atlas);
// Shared staging variant. The caller provides at least 32 * 31 RGBA pixels.
BuiltinAtlasMetadata load_builtin_atlas_pixels(AtlasBackend& atlas, std::uint32_t* pixels);

struct AtlasUploadBox {
    std::uint32_t left, top, front, right, bottom, back;
};
// Original RVA 0x7f1dc integer/box construction, before the COM call.
AtlasUploadBox make_original_atlas_box(std::uint16_t x, std::uint16_t y,
                                       std::uint32_t width, std::uint32_t height) noexcept;

} // namespace neptune::resource_core
