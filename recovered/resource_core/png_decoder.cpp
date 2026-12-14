#include "png_decoder.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <limits>

#define MINIZ_HEADER_FILE_ONLY
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_ARCHIVE_APIS
#define MINIZ_NO_ZLIB_APIS
#include "third_party/miniz/miniz.c"

namespace neptune::resource_core {
namespace {
std::uint32_t be32(const std::uint8_t* p) noexcept {
    return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) |
           (std::uint32_t(p[2]) << 8) | p[3];
}
// Deliberate original quirk, visible both in tRNS (0xafb7c) and 16-bit
// comparisons (0xaf284). Do not replace this with a conventional BE16.
std::uint32_t original_transparency16(const std::uint8_t* p) noexcept {
    return 255u * p[0] + p[1];
}
struct Header {
    std::uint32_t width = 0, height = 0;
    unsigned depth = 0, color = 0, channels = 0, interlace = 0;
    std::array<std::array<std::uint8_t, 4>, 256> palette{};
    std::size_t palette_count = 0;
    std::uint32_t transparent_gray = 0xffffffffu;
    std::array<std::uint32_t, 3> transparent_rgb{{0xffffffffu, 0xffffffffu, 0xffffffffu}};
    Header() { for (auto& entry : palette) { entry[3] = 255; } }
};
struct Pass { std::uint32_t x, y, dx, dy; };
constexpr std::array<Pass, 7> adam7{{
    {0,0,8,8}, {4,0,8,8}, {0,4,4,8}, {2,0,4,4},
    {0,2,2,4}, {1,0,2,2}, {0,1,1,2}
}};
std::uint32_t extent(std::uint32_t size, std::uint32_t start, std::uint32_t step) noexcept {
    return size <= start ? 0 : 1u + (size - start - 1u) / step;
}
std::size_t row_bytes(const Header& h, std::uint32_t width) noexcept {
    return (std::size_t(width) * h.channels * h.depth + 7u) / 8u;
}
unsigned sample(const std::uint8_t* row, std::size_t index, unsigned depth) noexcept {
    if (depth == 8) { return row[index]; }
    if (depth == 16) { return (unsigned(row[index * 2]) << 8) | row[index * 2 + 1]; }
    const auto bit = index * depth;
    return (row[bit / 8] >> (8u - depth - unsigned(bit % 8))) & ((1u << depth) - 1u);
}
std::uint8_t paeth(unsigned a, unsigned b, unsigned c) noexcept {
    const auto p = int(a) + int(b) - int(c);
    const auto abs = [](int x) { return x < 0 ? -x : x; };
    const int pa = abs(p - int(a)), pb = abs(p - int(b)), pc = abs(p - int(c));
    return static_cast<std::uint8_t>(pa <= pb && pa <= pc ? a : pb <= pc ? b : c);
}
void unfilter(std::vector<std::uint8_t>& row, const std::vector<std::uint8_t>& previous,
              std::size_t bpp, unsigned filter) {
    for (std::size_t i = 0; i < row.size(); ++i) {
        const auto a = i >= bpp ? row[i - bpp] : 0u;
        const auto b = previous[i];
        const auto c = i >= bpp ? previous[i - bpp] : 0u;
        unsigned predictor = 0;
        if (filter == 1) { predictor = a; }
        else if (filter == 2) { predictor = b; }
        else if (filter == 3) { predictor = (a + b) / 2u; }
        else if (filter == 4) { predictor = paeth(a, b, c); }
        row[i] = static_cast<std::uint8_t>(row[i] + predictor);
    }
}
bool rgba_row(const Header& h, const std::vector<std::uint8_t>& row,
              std::uint32_t width, std::vector<std::uint8_t>& rgba) {
    for (std::uint32_t x = 0; x < width; ++x) {
        auto* p = rgba.data() + std::size_t(x) * 4;
        const auto first = std::size_t(x) * h.channels;
        const auto read = [&](unsigned channel) { return sample(row.data(), first + channel, h.depth); };
        const auto byte = [&](unsigned channel) { return static_cast<std::uint8_t>(read(channel) >> (h.depth == 16 ? 8 : 0)); };
        const auto transparent_value = [&](unsigned channel) {
            return h.depth == 16 ? original_transparency16(row.data() + (first + channel) * 2) : read(channel);
        };
        p[3] = 255;
        switch (h.color) {
        case 0: {
            const auto gray = read(0);
            p[0] = p[1] = p[2] = h.depth < 8 ? static_cast<std::uint8_t>(gray * 255u / ((1u << h.depth) - 1u)) : byte(0);
            if (transparent_value(0) == h.transparent_gray) { p[3] = 0; }
            break;
        }
        case 2:
            p[0] = byte(0); p[1] = byte(1); p[2] = byte(2);
            if (transparent_value(0) == h.transparent_rgb[0] && transparent_value(1) == h.transparent_rgb[1] &&
                transparent_value(2) == h.transparent_rgb[2]) { p[3] = 0; }
            break;
        case 3: {
            const auto i = read(0);
            if (i >= h.palette_count) { return false; }
            std::copy(h.palette[i].begin(), h.palette[i].end(), p);
            break;
        }
        case 4: p[0] = p[1] = p[2] = byte(0); p[3] = byte(1); break;
        case 6: p[0] = byte(0); p[1] = byte(1); p[2] = byte(2); p[3] = byte(3); break;
        default: return false;
        }
    }
    return true;
}
} // namespace

bool ReconstructedPngDecoder::decode_rgba8(ByteView png, DecodedRgba& decoded) {
    decoded = {};
    error_.clear();
    const auto reject = [this](const char* reason) { error_ = reason; return false; };
    constexpr std::uint8_t signature[]{137,80,78,71,13,10,26,10};
    if (!png.data || png.size < 8 || std::memcmp(png.data, signature, 8) != 0) { return reject("PNG signature"); }
    Header h;
    std::vector<std::uint8_t> idat;
    bool ihdr = false, ended = false;
    std::size_t cursor = 8;
    while (cursor < png.size) {
        if (png.size - cursor < 12) { return reject("Truncated PNG chunk"); }
        const auto length = be32(png.data + cursor);
        if (length > png.size - cursor - 12) { return reject("PNG chunk outside input"); }
        const auto* kind = png.data + cursor + 4;
        const auto* data = png.data + cursor + 8;
        const auto is = [kind](const char* name) { return std::memcmp(kind, name, 4) == 0; };
        if (!ihdr && !is("IHDR")) { return reject("PNG has no first IHDR"); }
        if (is("IHDR")) {
            if (ihdr || length != 13) { return reject("PNG IHDR shape"); }
            h.width = be32(data); h.height = be32(data + 4);
            h.depth = data[8]; h.color = data[9]; h.interlace = data[12];
            if (!h.width || !h.height || h.width > 0x7fffffffu || h.height > 0x7fffffffu ||
                std::uint64_t(h.width) * h.height * 4u > std::numeric_limits<std::uint32_t>::max()) {
                return reject("PNG output shape exceeds original uint32 consumer");
            }
            if (data[10] || data[11] || h.interlace > 1) { return reject("Unsupported PNG method"); }
            if (h.color == 0 || h.color == 3) { h.channels = 1; }
            else if (h.color == 2) { h.channels = 3; }
            else if (h.color == 4) { h.channels = 2; }
            else if (h.color == 6) { h.channels = 4; }
            else { return reject("Unsupported PNG color type"); }
            const bool valid_depth = h.depth == 8 || (h.depth == 16 && h.color != 3) ||
                ((h.depth == 1 || h.depth == 2 || h.depth == 4) && (h.color == 0 || h.color == 3));
            if (!valid_depth) { return reject("Unsupported PNG bit depth"); }
            ihdr = true;
        } else if (is("PLTE")) {
            h.palette_count = std::min<std::size_t>(length / 3u, 256u);
            for (std::size_t i = 0; i < h.palette_count; ++i) {
                std::copy_n(data + i * 3, 3, h.palette[i].begin());
            }
        } else if (is("tRNS")) {
            if (h.color == 3) {
                for (std::size_t i = 0; i < std::min<std::size_t>(length, 256); ++i) { h.palette[i][3] = data[i]; }
            } else if (h.color == 0) {
                if (length < 2) { return reject("Truncated gray tRNS"); }
                h.transparent_gray = original_transparency16(data);
            } else if (h.color == 2) {
                if (length < 6) { return reject("Truncated RGB tRNS"); }
                for (std::size_t i = 0; i < 3; ++i) { h.transparent_rgb[i] = original_transparency16(data + 2 * i); }
            }
        } else if (is("IDAT")) {
            idat.insert(idat.end(), data, data + length);
        } else if (is("IEND")) {
            ended = true;
        }
        // 0xb0064 reads the chunk CRC, but no original consumer checks it.
        // Preserve that behavior; extraction tooling independently checks CRC.
        cursor += std::size_t(length) + 12;
        if (ended) { break; }
    }
    if (!ihdr || !ended || idat.empty()) { return reject("Incomplete PNG stream"); }
    std::array<Pass, 7> passes = adam7;
    std::size_t pass_count = 7;
    if (!h.interlace) { passes[0] = {0,0,1,1}; pass_count = 1; }
    std::size_t expected = 0;
    for (std::size_t i = 0; i < pass_count; ++i) {
        const auto& p = passes[i];
        const auto width = extent(h.width, p.x, p.dx), height = extent(h.height, p.y, p.dy);
        if (width && height) { expected += (row_bytes(h, width) + 1) * height; }
    }
    std::vector<std::uint8_t> raw(expected);
    const auto count = tinfl_decompress_mem_to_mem(raw.data(), raw.size(), idat.data(), idat.size(), TINFL_FLAG_PARSE_ZLIB_HEADER);
    if (count != expected) { return reject("PNG zlib data or decoded scanline size"); }
    DecodedRgba result;
    result.width = h.width; result.height = h.height;
    result.pixels.resize(std::size_t(h.width) * h.height * 4);
    std::size_t at = 0;
    const auto bpp = std::max<std::size_t>(1u, h.channels * h.depth / 8u);
    for (std::size_t i = 0; i < pass_count; ++i) {
        const auto& p = passes[i];
        const auto width = extent(h.width, p.x, p.dx), height = extent(h.height, p.y, p.dy);
        if (!width || !height) { continue; }
        const auto stride = row_bytes(h, width);
        std::vector<std::uint8_t> previous(stride), row(stride), rgba(std::size_t(width) * 4);
        for (std::uint32_t y = 0; y < height; ++y) {
            const auto filter = raw[at++];
            if (filter > 4) { return reject("Unsupported PNG row filter"); }
            std::copy_n(raw.data() + at, stride, row.begin()); at += stride;
            unfilter(row, previous, bpp, filter);
            if (!rgba_row(h, row, width, rgba)) { return reject("PNG palette index outside PLTE"); }
            for (std::uint32_t x = 0; x < width; ++x) {
                const auto output = (std::size_t(p.y + y * p.dy) * h.width + p.x + x * p.dx) * 4;
                std::copy_n(rgba.data() + std::size_t(x) * 4, 4, result.pixels.data() + output);
            }
            previous.swap(row);
        }
    }
    decoded = std::move(result);
    return true;
}
} // namespace neptune::resource_core
