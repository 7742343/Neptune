#pragma once
// Shared test layout used by the geometry and shape probe DLLs.
#include "text_geometry.hpp"
#include "../resource_core/atlas_cpu.hpp"
#include <cstring>

namespace geometry_test {
namespace F = neptune::font;
namespace G = neptune::geometry;
namespace R = neptune::resource_core;
using Upload = void(*)(void*, unsigned, unsigned, unsigned, unsigned, const std::uint8_t*, unsigned);
struct Inputs {
    F::FontGroup* groups;
    F::RasterContext* font;
    std::uint32_t* staging;
    R::BitmapAtlasAllocator::Words* words;
    Upload upload;
    void* user;
    std::uint64_t lookup_only;
    G::Buffers* geometry;
    G::TextScratch* scratch;
    std::uint32_t colors[4];
    float radius;
    std::uint16_t flags, reserved;
};
static_assert(sizeof(Inputs) == 96 && offsetof(Inputs, geometry) == 56);
static_assert(sizeof(G::Buffers) == 80 && sizeof(G::TextScratch) == 32);

inline void test_fail(void*, const char*) { throw 7; }
struct Fail final : R::FailurePolicy {
    void fail(const R::Failure&) override { throw 7; }
};
struct Atlas final : R::AtlasBackend {
    Inputs& in;
    Fail policy;
    R::BitmapAtlasAllocator allocator;
    explicit Atlas(Inputs& i) : in(i), allocator(policy, *i.words) {}
    ~Atlas() override { *in.words = allocator.words(); }
    R::AtlasPosition reserve(std::uint16_t w, std::uint16_t h) override { return allocator.reserve(w, h); }
    void upload(const R::RgbaUpload& r) override {
        in.upload(in.user, r.position.x, r.position.y, r.width, r.height, r.rgba, r.row_pitch);
    }
};
inline float as_float(std::uint64_t n) {
    const auto bits = static_cast<std::uint32_t>(n);
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
} // namespace geometry_test
