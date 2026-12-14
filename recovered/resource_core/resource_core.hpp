#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

// Reconstructed declarations, not original author names. See CONTRACT.md.
namespace neptune::resource_core {

struct ByteView {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
};

enum class FailureKind {
    table_full = 1, duplicate_hash, zero_width,
    archive_too_short, archive_magic, archive_index_too_small,
    archive_index_outside_file, archive_marker_truncated, archive_marker,
    archive_name_unterminated, archive_offset_truncated, archive_size_truncated,
    archive_payload_offset, archive_payload_range, png_decode, decoded_image_shape,
    atlas_full, atlas_not_initialized
};

struct Failure {
    FailureKind kind;
    std::uint32_t original_rva;
    std::uint32_t fastfail_code; // 7 for the recovered image-table failures; otherwise 0.
    std::uint8_t ui_error;       // 0xa45bc error value, or 0 if not applicable.
};

// Must not return. Production owns fail-fast / UI shutdown integration.
// A test-only implementation may throw FailureException to inspect the state.
class FailurePolicy {
public:
    virtual ~FailurePolicy() = default;
    virtual void fail(const Failure& failure) = 0;
};

class FailureException final : public std::runtime_error {
public:
    explicit FailureException(Failure failure);
    const Failure detail;
};

struct TextureSlot {
    std::uint32_t hash;
    std::uint8_t occupied;
    std::uint8_t reserved_05;
    std::uint16_t width;
    std::uint16_t height;
    std::uint16_t reserved_0a;
    float u0;
    float v0;
    float u1;
    float v1;
};
static_assert(sizeof(TextureSlot) == 0x1c);
static_assert(offsetof(TextureSlot, occupied) == 4);
static_assert(offsetof(TextureSlot, width) == 6);
static_assert(offsetof(TextureSlot, height) == 8);
static_assert(offsetof(TextureSlot, u0) == 0xc);
static_assert(offsetof(TextureSlot, v1) == 0x18);

struct AtlasPosition { std::uint16_t x; std::uint16_t y; };
struct RgbaUpload {
    AtlasPosition position;
    std::uint16_t width;
    std::uint16_t height;
    const std::uint8_t* rgba;
    std::uint32_t row_pitch;
};

// Required real dependency: there is deliberately no default/no-op backend.
// reserve corresponds to RVA 0x7effc, upload to RVA 0x7f1dc.
// reserve arguments are the actual low 16 bits consumed by 0x7effc.
class AtlasBackend {
public:
    virtual ~AtlasBackend() = default;
    virtual AtlasPosition reserve(std::uint16_t padded_width, std::uint16_t padded_height) = 0;
    virtual void upload(const RgbaUpload& request) = 0;
};

class TextureIndex final {
public:
    static constexpr std::size_t slot_count = 1024;
    static constexpr std::size_t byte_size = 0x7000;
    static constexpr float uv_scale = 1.0f / 2048.0f; // raw float bits 0x3a000000, RVA 0x1e7a0c.
    using Slots = std::array<TextureSlot, slot_count>;

    explicit TextureIndex(FailurePolicy& failures) noexcept;
    // Borrow the A8A8C allocation owned by the render session. Do not clear it:
    // the same live table is consumed by resource loading and draw_reader.
    TextureIndex(FailurePolicy& failures, Slots& storage) noexcept;
    void clear() noexcept; // RVA 0xa8a8c: all 0x7000 bytes zero.
    const TextureSlot* lookup(std::uint32_t hash) const; // RVA 0xa8a2c.
    // Raw original argument contract. pixel_bytes is truncated to complete RGBA
    // pixels, divided by width; stored height is low 16 bits. No invented
    // divisibility check. The backend owns actual pointer readability/upload.
    const TextureSlot& insert(std::uint32_t hash, std::uint16_t width,
                              std::uint32_t pixel_bytes, const std::uint8_t* rgba,
                              AtlasBackend& atlas); // RVA 0xa8ab8.
    const Slots& slots() const noexcept { return borrowed_ ? *borrowed_ : slots_; }
    ByteView raw_bytes() const noexcept;
private:
    FailurePolicy& failures_;
    Slots slots_{};
    Slots* borrowed_ = nullptr;
    Slots& writable_slots() noexcept { return borrowed_ ? *borrowed_ : slots_; }
};
static_assert(sizeof(std::array<TextureSlot, TextureIndex::slot_count>) == TextureIndex::byte_size);

struct AssetEntry {
    std::string name;
    std::uint32_t index_offset;
    std::uint32_t payload_offset; // relative to the complete Asserts.dat file.
    std::uint32_t payload_size;
    bool is_png;
    std::uint32_t name_hash131;
};

// Non-owning view: input must outlive this object and returned payload views.
// Includes non-PNG descriptors without interpreting/logging their contents.
class AssertsArchive final {
public:
    static AssertsArchive parse(ByteView bytes, FailurePolicy& failures);
    const std::vector<AssetEntry>& entries() const noexcept { return entries_; }
    ByteView payload(const AssetEntry& entry) const;
    std::uint32_t index_end() const noexcept { return index_end_; }
private:
    ByteView bytes_{};
    std::uint32_t index_end_ = 0;
    std::vector<AssetEntry> entries_;
};

struct DecodedRgba {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> pixels;
};

// Decoder dependency for the original 0xaf8c0 role. Concrete reconstruction
// is supplied in png_decoder.hpp; callers may inject a verified alternative.
class PngDecoder {
public:
    virtual ~PngDecoder() = default;
    virtual bool decode_rgba8(ByteView png, DecodedRgba& decoded) = 0;
};

void apply_original_alpha_threshold(DecodedRgba& image, FailurePolicy& failures);

struct PngLoadSummary {
    std::size_t png_registered = 0;
    std::size_t non_png_not_handled = 0;
};

// The non-PNG branch at RVA 0xa52af..0xa5308 is intentionally outside this
// PNG loader, and is reported rather than silently treated as handled.
PngLoadSummary load_png_entries(const AssertsArchive& archive, TextureIndex& index,
                               PngDecoder& decoder, AtlasBackend& atlas,
                               FailurePolicy& failures);

} // namespace neptune::resource_core
