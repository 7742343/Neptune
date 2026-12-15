#include "shapes.hpp"
#include "../resource_core/atlas_cpu.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace neptune::geometry {
namespace {
using Memory = font::RasterMemory;
constexpr std::uint16_t closed_path = 1;
constexpr std::uint16_t no_rounding = 0x100;

std::size_t vertex_count(const Buffers& buffers) {
    return buffers.vertex_base ? static_cast<std::size_t>(buffers.vertex_cursor - buffers.vertex_base) : 0;
}

bool finite(Point p) { return std::isfinite(p.x) && std::isfinite(p.y); }
bool same(Point p, Point q) { return p.x == q.x && p.y == q.y; }
Point offset(Point p, Point direction, float distance) {
    return {p.x + direction.x * distance, p.y + direction.y * distance};
}

Point normal(Point a, Point b) {
    const double dx = static_cast<double>(b.x) - a.x;
    const double dy = static_cast<double>(b.y) - a.y;
    const double length = std::sqrt(dx * dx + dy * dy);
    if (!length) return {};
    return {static_cast<float>(dy / length), static_cast<float>(-dx / length)};
}

Point join(Point before, Point after) {
    const Point average{(before.x + after.x) * 0.5f, (before.y + after.y) * 0.5f};
    const float squared = average.x * average.x + average.y * average.y;
    if (squared < 1e-6f) return after; // Reversal at a shared endpoint.
    const float scale = std::min(100.0f, 1.0f / squared);
    return {average.x * scale, average.y * scale};
}

// Connect two adjacent pairs in a strip, in clockwise screen order.
void connect(std::uint32_t*& indices, std::uint32_t a, std::uint32_t b) {
    *indices++ = a; *indices++ = b;     *indices++ = b + 1;
    *indices++ = a; *indices++ = b + 1; *indices++ = a + 1;
}

bool nonempty_polygon(const Point* p, unsigned count) {
    if (!p) return false;
    double twice_area = 0;
    for (unsigned n = 0, prev = count - 1; n < count; prev = n++) {
        if (!finite(p[n])) return false;
        twice_area += static_cast<double>(p[prev].x) * p[n].y - static_cast<double>(p[n].x) * p[prev].y;
    }
    return twice_area != 0;
}

// Reuse the path storage when idle. If a path is in progress, drawing a rectangle
// must neither consume it nor truncate a corner when it is close to capacity.
template<class Emit>
void with_rectangle_path(Buffers& buffers, Point lo, Point hi, float radius, std::uint16_t flags, Emit emit) {
    Buffers scratch{};
    Point local[1440];
    scratch.path = buffers.path_count ? local : buffers.path;
    path_rectangle(scratch, lo, hi, radius, flags);
    emit(scratch.path, scratch.path_count);
}

bool missing_vertex(Point p) {
    std::uint64_t bits;
    std::memcpy(&bits, &p, sizeof(bits));
    return bits == 0;
}
} // namespace

void initialize_line_textures(Buffers& buffers, LineTextures& lines, std::uint32_t* staging,
                              resource_core::AtlasBackend& atlas) {
    const auto data = resource_core::load_builtin_atlas_pixels(atlas, staging);
    buffers.white_uv = {data.white_center_uv[0], data.white_center_uv[1]};
    for (std::size_t row = 0; row < data.row_spans.size(); ++row) {
        const auto& span = data.row_spans[row];
        lines.uv[row][0] = {span.u0, span.v0};
        lines.uv[row][1] = {span.u1, span.v1};
    }
}

void arbitrary_quad(Buffers& buffers, const Memory& memory, const Point* points,
                    const Point* uv, std::uint32_t color) {
    if (!points || !uv) return;
    for (int k = 0; k < 4; ++k) if (!finite(points[k]) || !finite(uv[k])) return;
    const auto first = static_cast<std::uint32_t>(vertex_count(buffers));
    reserve(buffers, memory, 6, 4, nullptr, nullptr);
    for (int k = 0; k < 4; ++k) *buffers.vertex_cursor++ = {points[k], uv[k], color};
    for (auto k : {0u, 1u, 2u, 0u, 2u, 3u}) *buffers.index_cursor++ = first + k;
}

void map_uv(Buffers& buffers, std::uint32_t count, const Point& lo, const Point& hi,
            const Point& uvlo, const Point& uvhi, bool clamp) {
    if (!count || count > vertex_count(buffers) || !finite(lo) || !finite(hi) ||
        !finite(uvlo) || !finite(uvhi)) return;
    auto map = [clamp](float p, float a, float b, float u, float v) {
        if (a == b) return u;
        double t = (static_cast<double>(p) - a) / (static_cast<double>(b) - a);
        if (clamp) t = std::clamp(t, 0.0, 1.0);
        return static_cast<float>(u + (static_cast<double>(v) - u) * t);
    };
    for (auto* v = buffers.vertex_cursor - count; v != buffers.vertex_cursor; ++v) {
        v->uv = {map(v->position.x, lo.x, hi.x, uvlo.x, uvhi.x),
                 map(v->position.y, lo.y, hi.y, uvlo.y, uvhi.y)};
    }
}

void image_rectangle(Buffers& buffers, const Memory& memory, const Point& lo, const Point& hi,
                     const Point& uvlo, const Point& uvhi, std::uint32_t color, float radius,
                     std::uint16_t flags) {
    if (!finite(lo) || !finite(hi) || !finite(uvlo) || !finite(uvhi) ||
        !std::isfinite(radius) || lo.x == hi.x || lo.y == hi.y) return;
    if (radius < 0.5f || (flags & 0x1f0) == no_rounding) {
        quad(buffers, memory, lo, hi, uvlo, uvhi, color, color, color, color);
        return;
    }
    if (!buffers.path) return;
    const auto first = vertex_count(buffers);
    with_rectangle_path(buffers, lo, hi, radius, flags, [&](const Point* p, std::uint32_t count) {
        convex_fill(buffers, memory, p, count, color);
    });
    map_uv(buffers, static_cast<std::uint32_t>(vertex_count(buffers) - first), lo, hi, uvlo, uvhi, true);
}

void quad_fill(Buffers& buffers, const Memory& memory, const Point* points, std::uint32_t color) {
    if (nonempty_polygon(points, 4)) convex_fill(buffers, memory, points, 4, color);
}
void triangle_fill(Buffers& buffers, const Memory& memory, const Point* points, std::uint32_t color) {
    if (nonempty_polygon(points, 3)) convex_fill(buffers, memory, points, 3, color);
}

void triangle_edges(Buffers& buffers, const Memory& memory, const Point* points,
                    const std::uint32_t* indices, std::uint32_t count, std::uint32_t color,
                    float thickness) {
    if (!points || !indices || !(thickness > 0) || !std::isfinite(thickness)) return;
    const Point uv[]{buffers.white_uv, buffers.white_uv, buffers.white_uv, buffers.white_uv};
    // The API supplies an index count only. The caller owns the point array and index range.
    for (; count >= 3; count -= 3, indices += 3) {
        for (int k = 0; k < 3; ++k) {
            const Point a = points[indices[k]], b = points[indices[(k + 1) % 3]];
            if (missing_vertex(a) || missing_vertex(b) || !finite(a) || !finite(b)) continue;
            const float dx = b.x - a.x, dy = b.y - a.y;
            if (dx * dx + dy * dy < 2.25f) continue;
            const Point n = normal(a, b);
            const float half = thickness * 0.5f;
            const Point corners[]{offset(a, n, half), offset(b, n, half),
                                  offset(b, n, -half), offset(a, n, -half)};
            arbitrary_quad(buffers, memory, corners, uv, color);
        }
    }
}

void polyline(Buffers& buffers, const Memory& memory, const LineTextures& lines, const Point* points,
              std::int32_t count, std::uint32_t color, std::uint16_t flags, float thickness) {
    if (!points || count < 2 || !(thickness > 0) || !std::isfinite(thickness)) return;
    const bool closed = (flags & closed_path) != 0;
    if (closed) while (count > 1 && same(points[count - 1], points[0])) --count;
    // Ignore repeated points without allocating a second copy of the path.
    std::uint32_t unique = 1;
    if (!finite(points[0])) return;
    for (int k = 1; k < count; ++k) {
        if (!finite(points[k])) return;
        if (!same(points[k - 1], points[k])) ++unique;
    }
    if (unique < 2) return;

    // An atlas row includes one transparent texel on either side of the strip.
    // Other widths use vertex alpha to form a one-pixel antialiasing fringe.
    const bool textured = thickness <= 30 && thickness == std::floor(thickness);
    const bool thin = thickness < 1;
    const std::uint32_t stride = textured ? 2u : thin ? 3u : 4u;
    const auto segments = closed ? unique : unique - 1;
    const auto per_segment = 6u * (stride - 1);
    const auto limit = std::numeric_limits<std::uint32_t>::max();
    const auto start = vertex_count(buffers);
    if (segments > limit / per_segment || start > limit || unique > (limit - start) / stride) return;
    reserve(buffers, memory, segments * per_segment, unique * stride, nullptr, nullptr);

    const auto first = static_cast<std::uint32_t>(start);
    const auto transparent = color & 0x00ffffffu;
    const float half = thickness * 0.5f;
    Point incoming = closed ? normal(points[count - 1], points[0]) : Point{};
    std::uint32_t current = first;
    for (int k = 0; k < count;) {
        const Point p = points[k];
        int next = k + 1;
        while (next < count && same(p, points[next])) ++next;
        const Point outgoing = next < count ? normal(p, points[next]) :
                               closed ? normal(p, points[0]) : incoming;
        const Point direction = !closed && !k ? outgoing : join(incoming, outgoing);
        auto emit = [&](float distance, Point uv, std::uint32_t tint) {
            *buffers.vertex_cursor++ = {offset(p, direction, distance), uv, tint};
        };
        if (textured) {
            const auto& span = lines.uv[static_cast<unsigned>(thickness)];
            emit(half + 1, span[0], color);
            emit(-half - 1, span[1], color);
        } else if (thin) {
            const auto opacity = static_cast<std::uint32_t>((color >> 24) * thickness + 0.5f);
            emit(1, buffers.white_uv, transparent);
            emit(0, buffers.white_uv, transparent | (opacity << 24));
            emit(-1, buffers.white_uv, transparent);
        } else {
            emit(half + 0.5f, buffers.white_uv, transparent);
            emit(half - 0.5f, buffers.white_uv, color);
            emit(-half + 0.5f, buffers.white_uv, color);
            emit(-half - 0.5f, buffers.white_uv, transparent);
        }
        if (next < count || closed) {
            const auto following = next < count ? current + stride : first;
            for (std::uint32_t lane = 0; lane + 1 < stride; ++lane)
                connect(buffers.index_cursor, current + lane, following + lane);
        }
        current += stride;
        incoming = outgoing;
        k = next;
    }
}

void path_stroke(Buffers& buffers, const Memory& memory, const LineTextures& lines,
                 std::uint32_t color, std::uint16_t flags, float thickness) {
    const auto count = buffers.path_count;
    buffers.path_count = 0;
    if (count <= 1440) polyline(buffers, memory, lines, buffers.path, static_cast<std::int32_t>(count),
                                color, flags, thickness);
}

void line(Buffers& buffers, const Memory& memory, const LineTextures& lines, const Point& a,
          const Point& b, std::uint32_t color, float thickness) {
    const Point points[]{a, b};
    polyline(buffers, memory, lines, points, 2, color, 0, thickness);
}

void quad_stroke(Buffers& buffers, const Memory& memory, const LineTextures& lines,
                 const Point* points, std::uint32_t color, float thickness) {
    polyline(buffers, memory, lines, points, 4, color, closed_path, thickness);
}

void triangle_stroke(Buffers& buffers, const Memory& memory, const LineTextures& lines,
                     const Point* points, std::uint32_t color, float thickness) {
    polyline(buffers, memory, lines, points, 3, color, closed_path, thickness);
}

void rectangle_stroke(Buffers& buffers, const Memory& memory, const LineTextures& lines,
                      const Point& lo, const Point& hi, std::uint32_t color, float radius,
                      std::uint16_t flags, float thickness) {
    if (!buffers.path || !finite(lo) || !finite(hi) || !std::isfinite(radius) ||
        lo.x == hi.x || lo.y == hi.y) return;
    with_rectangle_path(buffers, lo, hi, radius, flags, [&](const Point* p, std::uint32_t count) {
        polyline(buffers, memory, lines, p, static_cast<std::int32_t>(count), color, closed_path, thickness);
    });
}
} // namespace neptune::geometry
