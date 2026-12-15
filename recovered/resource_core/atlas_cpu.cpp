#include "atlas_cpu.hpp"

#include <algorithm>
#include <cstring>
#include <exception>
#include <limits>

namespace neptune::resource_core {

BitmapAtlasAllocator::BitmapAtlasAllocator(FailurePolicy& failures) noexcept : failures_(failures) {}
BitmapAtlasAllocator::BitmapAtlasAllocator(FailurePolicy& failures, const Words& observed_state) noexcept
    : failures_(failures), words_(observed_state) {}

void BitmapAtlasAllocator::clear() noexcept { std::memset(words_.data(), 0, byte_size); }
ByteView BitmapAtlasAllocator::raw_bytes() const noexcept {
    return {reinterpret_cast<const std::uint8_t*>(words_.data()), byte_size};
}

AtlasPosition BitmapAtlasAllocator::reserve(std::uint16_t pixel_width, std::uint16_t pixel_height) {
    const std::uint32_t width = (static_cast<std::uint32_t>(pixel_width) + 3u) >> 2u;
    const std::uint32_t height = (static_cast<std::uint32_t>(pixel_height) + 3u) >> 2u;
    for (std::uint32_t word = 0; word < word_count; ++word) {
        const auto snapshot = words_[word];
        if (snapshot == std::numeric_limits<std::uint64_t>::max()) { continue; }
        for (std::uint32_t bit = 0; bit < 64; ++bit) {
            if ((snapshot & (std::uint64_t{1} << bit)) != 0) { continue; }
            const auto first = word * 64u + bit;
            const auto x = first & 0x1ffu;
            const auto y = first >> 9u;
            if (x + width > 512u || y + height > 512u) { continue; }
            bool vacant = true;
            for (std::uint32_t row = 0; row < height && vacant; ++row) {
                for (std::uint32_t column = 0; column < width; ++column) {
                    const auto cell = x + ((y + row) << 9u) + column;
                    if ((words_[cell >> 6u] & (std::uint64_t{1} << (cell & 63u))) != 0) {
                        vacant = false;
                        break;
                    }
                }
            }
            if (!vacant) { continue; }
            for (std::uint32_t row = 0; row < height; ++row) {
                for (std::uint32_t column = 0; column < width; ++column) {
                    const auto cell = x + ((y + row) << 9u) + column;
                    words_[cell >> 6u] |= std::uint64_t{1} << (cell & 63u);
                }
            }
            return {static_cast<std::uint16_t>(x * 4u), static_cast<std::uint16_t>(y * 4u)};
        }
    }
    failures_.fail(Failure{FailureKind::atlas_full, 0x7f14a, 7, 0});
    std::terminate();
}

BuiltinAtlasMetadata load_builtin_atlas_pixels(AtlasBackend& atlas) {
    std::array<std::uint32_t, 32 * 31> pixels;
    return load_builtin_atlas_pixels(atlas, pixels.data());
}

BuiltinAtlasMetadata load_builtin_atlas_pixels(AtlasBackend& atlas, std::uint32_t* pixels) {
    BuiltinAtlasMetadata metadata;
    const std::uint32_t white = 0xffffffffu;
    const auto white_at = atlas.reserve(1, 1);
    metadata.white_center_uv = {
        (static_cast<float>(white_at.x) + 0.5f) * TextureIndex::uv_scale,
        (static_cast<float>(white_at.y) + 0.5f) * TextureIndex::uv_scale
    };
    atlas.upload({white_at, 1, 1, reinterpret_cast<const std::uint8_t*>(&white), 4});
    const auto triangle_at = atlas.reserve(32, 31);
    std::fill_n(pixels, 32 * 31, 0u);
    for (std::uint32_t row = 0; row < 31; ++row) {
        const auto left = (32u - row) / 2u;
        for (std::uint32_t column = 0; column < row; ++column) {
            pixels[row * 32u + left + column] = 0xffffffffu;
        }
        const float v = (static_cast<float>(triangle_at.y + row + 1u) * TextureIndex::uv_scale +
                         static_cast<float>(triangle_at.y + row) * TextureIndex::uv_scale) * 0.5f;
        metadata.row_spans[row] = {
            static_cast<float>(triangle_at.x - 1u + left) * TextureIndex::uv_scale, v,
            static_cast<float>(triangle_at.x + row + 1u + left) * TextureIndex::uv_scale, v
        };
    }
    atlas.upload({triangle_at, 32, 31, reinterpret_cast<const std::uint8_t*>(pixels), 128});
    return metadata;
}

AtlasUploadBox make_original_atlas_box(std::uint16_t x, std::uint16_t y,
                                       std::uint32_t width, std::uint32_t height) noexcept {
    return {x, y, 0, static_cast<std::uint32_t>(x) + width,
            static_cast<std::uint32_t>(y) + height, 1};
}

} // namespace neptune::resource_core
