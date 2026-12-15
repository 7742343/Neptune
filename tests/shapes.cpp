#include "probe_inputs.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace G = neptune::geometry;
namespace R = neptune::resource_core;
using neptune::font::RasterMemory;
using G::Point;
using Word = std::uint64_t;
extern "C" __declspec(dllimport) Word shape_probe(unsigned, Word, Word, Word, Word, Word, const RasterMemory*);

namespace {
constexpr std::uint32_t color = 0x80402010;
constexpr Point square[]{{2,2}, {12,2}, {12,12}, {2,12}};
constexpr Point uv[]{{0,0}, {1,0}, {1,1}, {0,1}};
void check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
bool equal(Point a, Point b) { return a.x == b.x && a.y == b.y; }

struct Capture final : R::FailurePolicy, R::AtlasBackend {
    R::BitmapAtlasAllocator allocator{*this};
    unsigned calls = 0;
    R::AtlasPosition area{};
    std::array<std::uint32_t, 32 * 31> pixels{};
    void fail(const R::Failure&) override { throw std::runtime_error("Unexpected atlas failure"); }
    R::AtlasPosition reserve(std::uint16_t w, std::uint16_t h) override { return allocator.reserve(w, h); }
    void upload(const R::RgbaUpload& upload) override {
        if (++calls % 2 == 1) {
            check(upload.width == 1 && upload.height == 1 && upload.row_pitch == 4 &&
                  std::all_of(upload.rgba, upload.rgba+4, [](auto value){ return value == 255; }), "white pixel");
        } else {
            check(upload.width == 32 && upload.height == 31 && upload.row_pitch == 128, "line texture size");
            area = upload.position;
            std::memcpy(pixels.data(), upload.rgba, sizeof(pixels));
        }
    }
};

struct Fixture {
    G::Buffers b{};
    G::LineTextures lines{};
    std::array<Point, 1440> path{};
    std::array<std::uint32_t, 1024> staging{};
    unsigned allocations = 0, frees = 0;
    static void* allocate(void* self, std::size_t bytes) {
        ++static_cast<Fixture*>(self)->allocations;
        return ::operator new(bytes);
    }
    static void release(void* self, void* p) {
        if (p) ++static_cast<Fixture*>(self)->frees;
        ::operator delete(p);
    }
    static void fail(void*, const char* reason) { throw std::runtime_error(reason); }
    const RasterMemory memory{this, allocate, release, fail};
    Fixture() {
        b.path = path.data();
        Capture atlas;
        G::initialize_line_textures(b, lines, staging.data(), atlas);
    }
    ~Fixture() {
        release(this, b.vertex_base);
        release(this, b.index_base);
        release(this, b.normals);
        if (allocations != frees && !std::uncaught_exceptions()) std::terminate();
    }
    std::size_t vertices() const { return b.vertex_base ? b.vertex_cursor - b.vertex_base : 0; }
    std::size_t indices() const { return b.index_base ? b.index_cursor - b.index_base : 0; }
    void validate() const {
        check(vertices() > 0 && indices() > 0 && indices() % 3 == 0, "missing triangles");
        for (const auto* i = b.index_base; i != b.index_cursor; ++i) check(*i < vertices(), "index out of range");
        for (const auto* v = b.vertex_base; v != b.vertex_cursor; ++v) {
            check(std::isfinite(v->position.x) && std::isfinite(v->position.y) &&
                  std::isfinite(v->uv.x) && std::isfinite(v->uv.y), "non-finite vertex");
        }
    }
};

void atlas_test(Fixture& f) {
    Capture atlas;
    f.staging.fill(0x12345678);
    G::initialize_line_textures(f.b, f.lines, f.staging.data(), atlas);
    const float scale = R::TextureIndex::uv_scale;
    check(atlas.calls == 2 && equal(f.b.white_uv, {scale/2, scale/2}), "atlas origin");
    check(std::equal(atlas.pixels.begin(), atlas.pixels.end(), f.staging.begin()), "staging mismatch");
    check(f.staging[992] == 0x12345678 && f.staging.back() == 0x12345678, "staging overrun");
    for (unsigned row = 0; row < 31; ++row) {
        const unsigned left = (32 - row) / 2;
        const auto& span = f.lines.uv[row];
        check(span[0].x == (atlas.area.x + left - 1) * scale && span[1].x - span[0].x == (row+2)*scale &&
              span[0].y == (atlas.area.y + row + 0.5f) * scale && span[1].y == span[0].y, "row coordinates");
        for (unsigned x = 0; x < 32; ++x) {
            const auto expected = x >= left && x < left + row ? 0xffffffffu : 0u;
            check(atlas.pixels[row*32+x] == expected, "line mask");
        }
    }
    Capture legacy;
    const auto metadata = R::load_builtin_atlas_pixels(legacy);
    check(legacy.pixels == atlas.pixels && metadata.row_spans[30].u1 == f.lines.uv[30][1].x,
          "shared and internal atlas buffers differ");
    G::initialize_line_textures(f.b, f.lines, f.staging.data(), atlas);
    check(atlas.calls == 4 && f.b.white_uv.x > scale/2, "overwrote an existing allocation");
}

void images(Fixture& f) {
    auto& b = f.b;
    G::arbitrary_quad(b, f.memory, square, uv, color);
    check(f.vertices() == 4 && f.indices() == 6, "quad size");
    for (unsigned k = 0; k < 4; ++k) {
        const auto& vertex = b.vertex_base[k];
        check(equal(vertex.position, square[k]) && equal(vertex.uv, uv[k]) && vertex.color == color, "quad data");
    }
    G::map_uv(b, 5, {}, {}, {}, {}, false);
    G::map_uv(b, 2, {4,4}, {10,10}, {1,1}, {0,0}, true);
    check(equal(b.vertex_base[1].uv, uv[1]) && equal(b.vertex_base[2].uv, {0,0}) &&
          equal(b.vertex_base[3].uv, {1,0}), "clamp or prefix changed");
    G::map_uv(b, 1, {4,8}, {5,8}, {1,1}, {0,0}, false);
    check(equal(b.vertex_base[3].uv, {3,1}), "extrapolation or zero extent");
    G::image_rectangle(b, f.memory, {}, {50,25}, {}, {1,1}, color, 4, 0x100);
    check(f.vertices() == 8 && f.indices() == 12, "no-rounding mask");
    G::path_append(b, {7,9});
    while (b.path_count < f.path.size()) G::path_append(b, {7,9});
    G::image_rectangle(b, f.memory, {}, {50,25}, {0.9f,0.8f}, {0.1f,0.2f}, color, 6, 0xf0);
    check(f.vertices() > 16 && b.path_count == f.path.size() && equal(f.path.back(), {7,9}), "rounded path isolation");
    for (auto* v = b.vertex_base+8; v != b.vertex_cursor; ++v) {
        check(v->uv.x >= 0.1f && v->uv.x <= 0.9f && v->uv.y >= 0.2f && v->uv.y <= 0.8f, "rounded UV");
    }
}

void polygons(Fixture& f) {
    auto& b = f.b;
    const Point flat[]{{1,2},{3,2},{4,2}};
    G::triangle_fill(b, f.memory, flat, color);
    check(!f.vertices(), "flat triangle");
    G::triangle_fill(b, f.memory, square, color);
    check(f.vertices() == 6 && f.indices() == 21, "filled triangle");
    G::quad_fill(b, f.memory, square, color);
    check(f.vertices() == 14 && f.indices() == 51, "filled quad");
    const Point points[]{{0,0},{1,1},{2.5f,1},{2.75f,1}};
    const std::uint32_t indices[]{0,1,2, 0,2,3, 1,2};
    G::triangle_edges(b, f.memory, points, indices, 8, color, 0.5f);
    check(f.vertices() == 18 && f.indices() == 57, "missing, short or incomplete edges");
    G::triangle_stroke(b, f.memory, f.lines, square, color, 2);
    G::quad_stroke(b, f.memory, f.lines, square, color, 2);
    check(f.vertices() == 32 && f.indices() == 99, "closed outlines");
    G::rectangle_stroke(b, f.memory, f.lines, {}, {32,32}, color, 10, 0xf0, 2.5f);
    check(!b.path_count && f.indices() > 99 + 4 * 18, "rounded rectangle outline");
}

void strokes(Fixture& f) {
    auto& b = f.b;
    const Point repeated[]{{1,1},{1,1},{8,1},{8,8},{1,1}};
    G::polyline(b, f.memory, f.lines, nullptr, 0, color, 0, 1);
    G::polyline(b, f.memory, f.lines, repeated, 2, color, 0, 1);
    for (float width : {-1.0f, 0.0f, std::numeric_limits<float>::infinity(),
                        std::numeric_limits<float>::quiet_NaN()}) {
        G::line(b, f.memory, f.lines, square[0], square[1], color, width);
    }
    check(!f.vertices() && !f.indices(), "degenerate strokes");
    G::polyline(b, f.memory, f.lines, repeated, 5, color, 1, 30);
    check(f.vertices() == 6 && f.indices() == 18 && b.index_base[13] == 0, "closure or duplicates");
    check(equal(b.vertex_base[0].uv, f.lines.uv[30][0]), "wrong atlas row");
    for (const auto& p : square) G::path_append(b, p);
    G::path_stroke(b, f.memory, f.lines, color, 0, 2);
    check(!b.path_count && f.vertices() == 14 && f.indices() == 36, "open path");
    G::line(b, f.memory, f.lines, square[0], square[1], color, 0.5f);
    check(f.vertices() == 20 && f.indices() == 48 && b.vertex_base[15].color == 0x40402010,
          "subpixel coverage");
    for (float width : {1.5f, 3.75f, 31.0f}) {
        const auto first = f.vertices();
        G::line(b, f.memory, f.lines, square[0], square[1], color, width);
        const auto* v = b.vertex_base + first;
        check(f.vertices() == first + 8 && v[0].color == (color & 0xffffff) && v[1].color == color &&
              v[3].position.y - v[0].position.y == width+1 && equal(v[0].uv, b.white_uv), "line fringe");
    }
    G::path_append(b, square[0]);
    G::path_stroke(b, f.memory, f.lines, color, 1, 1);
    check(!b.path_count, "single point path not consumed");
}

void growth(Fixture& f) {
    auto& b = f.b;
    G::arbitrary_quad(b, f.memory, square, uv, color);
    std::vector<Point> many(12001);
    for (std::size_t i = 0; i < many.size(); ++i) {
        many[i] = {static_cast<float>(i), static_cast<float>(i % 3)};
    }
    G::polyline(b, f.memory, f.lines, many.data(), static_cast<int>(many.size()), color, 0, 3.5f);
    check(f.allocations == 4 && f.frees == 2 && f.vertices() == 48008 && f.indices() == 216006,
          "geometry allocation growth");
    check(equal(b.vertex_base[2].position, square[2]) && b.index_base[5] == 3 && b.index_base[6] == 4,
          "previous quad lost on resize");
    f.validate();
    // A new frame starts at the base, but the previous allocations still belong to us.
    b.vertex_cursor = b.vertex_base;
    b.index_cursor = b.index_base;
    G::reserve(b, f.memory, 350000, 90000, nullptr, nullptr);
    check(f.allocations == 6 && f.frees == 4, "old empty buffers leaked during growth");
    G::arbitrary_quad(b, f.memory, square, uv, color);
}

void probe(Fixture& f) {
    ShapeInputs input{};
    R::BitmapAtlasAllocator::Words words{};
    input.base.words = &words;
    input.base.staging = f.staging.data();
    input.base.geometry = &f.b;
    input.base.radius = 2;
    input.lines = &f.lines;
    unsigned calls = 0;
    input.base.user = &calls;
    input.base.upload = [](void* p, unsigned, unsigned, unsigned, unsigned, const std::uint8_t*, unsigned) {
        ++*static_cast<unsigned*>(p);
    };
    auto call = [&](unsigned mode, Word a, Word b, Word c, Word d) {
        return shape_probe(mode, a, b, c, d, reinterpret_cast<Word>(&input), &f.memory);
    };
    check(call(53,0,0,0,0) == 0 && calls == 2 && words[0] != 0, "probe atlas");
    check(call(41, reinterpret_cast<Word>(square), reinterpret_cast<Word>(uv), color, 0) == 0 &&
          f.vertices() == 4 && f.indices() == 6, "probe quad");
    check(call(47, reinterpret_cast<Word>(square), 4, color, 1) == 0 &&
          f.vertices() == 12 && f.indices() == 30, "probe stroke");
    check(call(31, reinterpret_cast<Word>(square), 0, 0, 0) == 0 && f.b.path_count == 1, "geometry delegation");
    const Word p = reinterpret_cast<Word>(square), opposite = reinterpret_cast<Word>(square+2);
    const Word u = reinterpret_cast<Word>(uv), v = reinterpret_cast<Word>(uv+2);
    const std::uint32_t edges[]{0,1,2};
    constexpr Word two = 0x40000000;
    input.base.colors[0] = color;
    input.base.flags = 0xf0;
    check(call(42, 12, p, opposite, u) == 0 && f.b.vertex_base[0].uv.x == 0, "probe UV");
    check(call(43, p, opposite, u, v) == 0 && f.vertices() > 20, "probe image");
    const auto before = f.vertices();
    check(call(44, p, color, 0, 0) == 0 && call(45, p, color, 0, 0) == 0 &&
          f.vertices() == before + 14, "probe polygons");
    check(call(46, p, reinterpret_cast<Word>(edges), 3, color) == 0 && f.vertices() == before + 26,
          "probe triangle edges");
    check(call(31, opposite, 0, 0, 0) == 0 && call(48, color, 0, two, 0) == 0 &&
          f.vertices() == before + 30 && f.b.path_count == 0, "probe path");
    check(call(49, p, opposite, color, two) == 0 && call(50, p, color, two, 0) == 0 &&
          call(51, p, color, two, 0) == 0 && f.vertices() == before + 48, "probe outlines");
    check(call(52, p, opposite, color, two) == 0 && f.vertices() > before + 56, "probe rectangle");
    check(call(54,0,0,0,0) == ~0ULL, "unknown probe operation");
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
    Fixture f;
    const std::string_view scenario(argv[1]);
    if (scenario == "atlas") { atlas_test(f); return 0; }
    if (scenario == "images") images(f);
    else if (scenario == "polygons") polygons(f);
    else if (scenario == "strokes") strokes(f);
    else if (scenario == "growth") growth(f);
    else if (scenario == "probe") probe(f);
    else return 2;
    f.validate();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
