#include "resource_core.hpp"
#include "primitives.hpp"

#include <cstring>
#include <exception>
#include <limits>
#include <utility>

namespace neptune::resource_core {
namespace {
[[noreturn]] void fail(FailurePolicy& policy, FailureKind kind, std::uint32_t rva,
                       std::uint32_t fastfail = 0, std::uint8_t ui_error = 0) {
    policy.fail(Failure{kind, rva, fastfail, ui_error});
    std::terminate(); // A returning policy must never turn failure into success.
}

std::uint32_t u32le(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}

void require_shape(const DecodedRgba& image, FailurePolicy& failures) {
    const std::uint64_t size = static_cast<std::uint64_t>(image.width) * image.height * 4u;
    // Valid-decoder contract for this integration, not a claim that original
    // malformed PNG paths implement these exact diagnostics.
    if (image.width == 0 || image.height == 0 || image.width > 0xffffu ||
        image.height > 0xffffu || size > std::numeric_limits<std::uint32_t>::max() ||
        size != image.pixels.size()) {
        fail(failures, FailureKind::decoded_image_shape, 0xa51db);
    }
}
} // namespace

FailureException::FailureException(Failure failure)
    : std::runtime_error("Neptune recovered resource failure"), detail(failure) {}

TextureIndex::TextureIndex(FailurePolicy& failures) noexcept : failures_(failures) {
    clear();
}

TextureIndex::TextureIndex(FailurePolicy& failures, Slots& storage) noexcept
    : failures_(failures), borrowed_(&storage) {}

void TextureIndex::clear() noexcept {
    // RVA 0xa8a90..0xa8ab0: allocate then memset exactly 0x7000 bytes.
    // Storage ownership is RAII in this reconstruction; no target heap pointer.
    std::memset(writable_slots().data(), 0, byte_size);
}

ByteView TextureIndex::raw_bytes() const noexcept {
    return {reinterpret_cast<const std::uint8_t*>(slots().data()), byte_size};
}

const TextureSlot* TextureIndex::lookup(std::uint32_t hash) const {
    std::uint32_t probe_hash = hash;
    for (std::uint32_t tried = 0; tried < slot_count; ++tried, ++probe_hash) {
        const auto& slot = slots()[probe_hash & 0x3ffu];
        if (slot.occupied == 0) { // 0xa8a50..0xa8a54; empty is tested before hash.
            return nullptr;
        }
        if (slot.hash == hash) { // 0xa8a56..0xa8a58.
            return &slot;
        }
    }
    // 0xa8a6a..0xa8a83: a full missing lookup is fatal, NOT ordinary not-found.
    fail(failures_, FailureKind::table_full, 0xa8a83, 7);
}

const TextureSlot& TextureIndex::insert(std::uint32_t hash, std::uint16_t width,
                                       std::uint32_t pixel_bytes, const std::uint8_t* rgba,
                                       AtlasBackend& atlas) {
    std::uint32_t probe_hash = hash;
    for (std::uint32_t tried = 0; tried < slot_count; ++tried, ++probe_hash) {
        auto& slot = writable_slots()[probe_hash & 0x3ffu];
        if (slot.occupied != 0) { // 0xa8af7.
            if (slot.hash == hash) { // 0xa8afd -> 0xa8b28 -> int29, never overwrite.
                fail(failures_, FailureKind::duplicate_hash, 0xa8b3b, 7);
            }
            continue;
        }
        if (width == 0) {
            // Original 0xa8b50 DIV faults before any slot writes. Represent that
            // exceptional input explicitly; do not pretend its CPU fault ABI is reproduced.
            fail(failures_, FailureKind::zero_width, 0xa8b50);
        }
        const auto height32 = (pixel_bytes >> 2u) / width;
        // Original commits these fields BEFORE reserve/upload. Do not invent
        // rollback if a backend failure interrupts this stage.
        slot.hash = hash;                         // 0xa8b53.
        slot.occupied = 1;                        // 0xa8b59.
        slot.width = width;                       // 0xa8b5d.
        slot.height = static_cast<std::uint16_t>(height32); // 0xa8b61.
        const auto where = atlas.reserve(
            static_cast<std::uint16_t>(static_cast<std::uint32_t>(width) + 1u),
            static_cast<std::uint16_t>(height32 + 1u)); // 0xa8b6e; 0x7effc consumes CX/DX.
        atlas.upload({where, width, slot.height, rgba, static_cast<std::uint32_t>(width) * 4u});
        // 0xa8b9a..0xa8bef. Exact integer-to-float conversion and power-of-two
        // scale, not integer casts of float values shown by some pseudocode.
        slot.u0 = static_cast<float>(where.x) * uv_scale;
        slot.v0 = static_cast<float>(where.y) * uv_scale;
        slot.u1 = static_cast<float>(static_cast<std::uint32_t>(where.x) + width) * uv_scale;
        slot.v1 = static_cast<float>(static_cast<std::uint32_t>(where.y) + slot.height) * uv_scale;
        return slot;
    }
    fail(failures_, FailureKind::table_full, 0xa8b3b, 7); // 0xa8b11..0xa8b3b.
}

AssertsArchive AssertsArchive::parse(ByteView bytes, FailurePolicy& failures) {
    if (bytes.data == nullptr || bytes.size < 12) {
        fail(failures, FailureKind::archive_too_short, 0xa50a7, 0, 0x0b);
    }
    if (u32le(bytes.data) != 0x4e654173u) {
        fail(failures, FailureKind::archive_magic, 0xa50bf, 0, 0x0c);
    }
    AssertsArchive result;
    result.bytes_ = bytes;
    result.index_end_ = u32le(bytes.data + 4); // 0xa50d5; file-relative index end.
    if (result.index_end_ < 12) {
        fail(failures, FailureKind::archive_index_too_small, 0xa50d8, 0, 0x0d);
    }
    if (result.index_end_ > bytes.size) {
        // Added bounded-view rule: original has no early check before traversal.
        fail(failures, FailureKind::archive_index_outside_file, 0xa50ef);
    }
    std::size_t cursor = 8; // 0xa50eb, not 12.
    while (cursor < result.index_end_) { // 0xa50f3 / 0xa5262; no sentinel/count field.
        const auto entry_at = cursor;
        if (result.index_end_ - cursor < 4) {
            fail(failures, FailureKind::archive_marker_truncated, 0xa5100, 0, 0x0e);
        }
        if (u32le(bytes.data + cursor) != 0x3e3e3e3eu) {
            fail(failures, FailureKind::archive_marker, 0xa510e, 0, 0x0f);
        }
        cursor += 4;
        const auto name_at = cursor;
        // Original strlen is unbounded before checking its endpoint; this view
        // does not reproduce out-of-file reads on malformed names.
        while (cursor < result.index_end_ && bytes.data[cursor] != 0) { ++cursor; }
        if (cursor == result.index_end_) {
            fail(failures, FailureKind::archive_name_unterminated, 0xa5135, 0, 0x10);
        }
        const auto name_size = cursor - name_at;
        std::string name(reinterpret_cast<const char*>(bytes.data + name_at), name_size);
        ++cursor;
        if (result.index_end_ - cursor < 4) {
            fail(failures, FailureKind::archive_offset_truncated, 0xa514a, 0, 0x11);
        }
        const auto offset = u32le(bytes.data + cursor);
        cursor += 4;
        if (offset > bytes.size) {
            fail(failures, FailureKind::archive_payload_offset, 0xa5169, 0, 0x12);
        }
        if (result.index_end_ - cursor < 4) {
            fail(failures, FailureKind::archive_size_truncated, 0xa5180);
        }
        const auto size = u32le(bytes.data + cursor);
        cursor += 4;
        if (size > bytes.size - offset) {
            fail(failures, FailureKind::archive_payload_range, 0xa5193, 0, 0x13);
        }
        // 0xa51a6 is a byte comparison of the final '.png', case sensitive.
        const bool png = name_size >= 4 && name.compare(name_size - 4, 4, ".png") == 0;
        const auto hash = neptune::recovered::hash131_signed_bytes_inferred(bytes.data + name_at, name_size);
        result.entries_.push_back({std::move(name), static_cast<std::uint32_t>(entry_at),
                                   offset, size, png, hash});
    }
    return result;
}

ByteView AssertsArchive::payload(const AssetEntry& entry) const {
    if (entry.payload_offset > bytes_.size || entry.payload_size > bytes_.size - entry.payload_offset) {
        throw std::out_of_range("AssetEntry does not describe this archive's byte view");
    }
    return {bytes_.data + entry.payload_offset, entry.payload_size};
}

void apply_original_alpha_threshold(DecodedRgba& image, FailurePolicy& failures) {
    require_shape(image, failures);
    for (std::size_t at = 0; at < image.pixels.size(); at += 4) {
        if (image.pixels[at + 3] < 0x3c) { // 0xa5206..0xa520e; equality 60 is preserved.
            std::memset(image.pixels.data() + at, 0, 4);
        }
    }
}

PngLoadSummary load_png_entries(const AssertsArchive& archive, TextureIndex& index,
                               PngDecoder& decoder, AtlasBackend& atlas,
                               FailurePolicy& failures) {
    PngLoadSummary summary;
    for (const auto& entry : archive.entries()) {
        if (!entry.is_png) {
            ++summary.non_png_not_handled;
            continue;
        }
        DecodedRgba decoded;
        if (!decoder.decode_rgba8(archive.payload(entry), decoded)) { // 0xa51c5..0xa51d6.
            fail(failures, FailureKind::png_decode, 0xa51cd, 0, 0x14);
        }
        apply_original_alpha_threshold(decoded, failures);
        index.insert(entry.name_hash131, static_cast<std::uint16_t>(decoded.width),
                     static_cast<std::uint32_t>(decoded.pixels.size()), decoded.pixels.data(), atlas);
        ++summary.png_registered;
        // Original frees decoded pixels at 0xa5255; vector lifetime does the same.
    }
    return summary;
}

} // namespace neptune::resource_core
