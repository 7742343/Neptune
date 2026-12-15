// Test-only C ABI for the geometry modes in verify.py.
#include "probe_inputs.hpp"

using namespace geometry_test;
using Word = std::uint64_t;
using Color = std::uint32_t;
extern "C" Word geometry_probe(unsigned, Word, Word, Word, Word, Word, const F::RasterMemory*);
extern "C" __declspec(dllexport) Word shape_probe(unsigned mode, Word a, Word b, Word c, Word d,
                                                   Word e, const F::RasterMemory* memory) {
    if (!e || !memory || mode > 53) return ~0ULL;
    if (mode < 41) return geometry_probe(mode, a, b, c, d, e, memory);
    auto& input = *reinterpret_cast<ShapeInputs*>(e);
    auto& in = input.base;
    if (!in.geometry || !input.lines) return ~0ULL;
    auto& g = *in.geometry;
    auto& lines = *input.lines;
    auto m = *memory;
    m.fail_fast = test_fail;
    const auto points = [](Word value) { return reinterpret_cast<const G::Point*>(value); };
    const float width = in.radius;
    try {
        switch (mode) {
        case 41: G::arbitrary_quad(g, m, points(a), points(b), static_cast<Color>(c)); break;
        case 42: G::map_uv(g, static_cast<std::uint32_t>(a), *points(b), *points(c),
                           points(d)[0], points(d)[1], in.colors[0] != 0); break;
        case 43: G::image_rectangle(g, m, *points(a), *points(b), *points(c), *points(d),
                                    in.colors[0], width, in.flags); break;
        case 44: G::quad_fill(g, m, points(a), static_cast<Color>(b)); break;
        case 45: G::triangle_fill(g, m, points(a), static_cast<Color>(b)); break;
        case 46: G::triangle_edges(g, m, points(a), reinterpret_cast<const std::uint32_t*>(b),
                                   static_cast<std::uint32_t>(c), static_cast<Color>(d), width); break;
        case 47: G::polyline(g, m, lines, points(a), static_cast<std::int32_t>(b),
                             static_cast<Color>(c), static_cast<std::uint16_t>(d), width); break;
        case 48: G::path_stroke(g, m, lines, static_cast<Color>(a), static_cast<std::uint16_t>(b),
                                as_float(c)); break;
        case 49: G::line(g, m, lines, *points(a), *points(b), static_cast<Color>(c), as_float(d)); break;
        case 50: G::quad_stroke(g, m, lines, points(a), static_cast<Color>(b), as_float(c)); break;
        case 51: G::triangle_stroke(g, m, lines, points(a), static_cast<Color>(b), as_float(c)); break;
        case 52: G::rectangle_stroke(g, m, lines, *points(a), *points(b), static_cast<Color>(c),
                                     as_float(d), in.flags, width); break;
        case 53: {
            if (!in.words || !in.staging || !in.upload) return ~0ULL;
            Atlas atlas(in);
            G::initialize_line_textures(g, lines, in.staging, atlas);
            break;
        }
        }
    } catch (int) { return 0x8000000000000007ULL; }
    return 0;
}
