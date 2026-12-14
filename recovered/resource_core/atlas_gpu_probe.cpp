#include "atlas_d3d11.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace neptune::resource_core;
namespace {
struct ThrowingPolicy final : FailurePolicy {
    void fail(const Failure& f) override { throw FailureException(f); }
};
void check(bool condition, const char* text) { if (!condition) { throw std::runtime_error(text); } }
void checked(HRESULT hr, const char* name) {
    if (FAILED(hr)) { std::cerr << name << " HRESULT=0x" << std::hex << static_cast<unsigned long>(hr) << std::dec << '\n'; throw std::runtime_error(name); }
}
template<class T> struct Com {
    T* value = nullptr;
    ~Com() { if (value) { value->Release(); } }
};
}

int main() {
    try {
        Com<ID3D11Device> device; Com<ID3D11DeviceContext> context;
        D3D_FEATURE_LEVEL feature{};
        const D3D_FEATURE_LEVEL levels[]{D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
        checked(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 3, D3D11_SDK_VERSION,
                                 &device.value, &feature, &context.value), "D3D11CreateDevice WARP");
        ThrowingPolicy failures;
        D3D11Atlas atlas(failures);
        checked(atlas.initialize(device.value, context.value), "Atlas initialize");
        D3D11_TEXTURE2D_DESC desc{}; atlas.texture()->GetDesc(&desc);
        check(desc.Width == 2048 && desc.Height == 2048 && desc.MipLevels == 1 && desc.ArraySize == 1 &&
              desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM && desc.SampleDesc.Count == 1 && desc.SampleDesc.Quality == 0 &&
              desc.Usage == D3D11_USAGE_DEFAULT && desc.BindFlags == D3D11_BIND_SHADER_RESOURCE &&
              desc.CPUAccessFlags == 0 && desc.MiscFlags == 0, "Original texture descriptor mismatch");
        D3D11_SHADER_RESOURCE_VIEW_DESC srv{}; atlas.shader_resource_view()->GetDesc(&srv);
        check(srv.Format == DXGI_FORMAT_R8G8B8A8_UNORM && srv.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2D &&
              srv.Texture2D.MostDetailedMip == 0 && srv.Texture2D.MipLevels == 1, "Original SRV descriptor mismatch");
        const auto builtin = load_builtin_atlas_pixels(atlas);
        check(builtin.white_center_uv[0] == 0.5f / 2048.0f && builtin.white_center_uv[1] == 0.5f / 2048.0f,
              "Builtin white coordinate mismatch");
        std::vector<std::uint8_t> rgba(4 * 3 * 4);
        for (std::size_t i = 0; i < rgba.size(); ++i) { rgba[i] = static_cast<std::uint8_t>(i * 13u + 7u); }
        TextureIndex index(failures);
        const auto& slot = index.insert(0x12345678u, 4, static_cast<std::uint32_t>(rgba.size()), rgba.data(), atlas);
        const auto x = static_cast<unsigned>(slot.u0 * 2048.0f), y = static_cast<unsigned>(slot.v0 * 2048.0f);
        check(x == 36 && y == 0 && slot.height == 3, "CPU atlas integrated position mismatch");

        desc.Usage = D3D11_USAGE_STAGING; desc.BindFlags = 0; desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        Com<ID3D11Texture2D> staging;
        checked(device.value->CreateTexture2D(&desc, nullptr, &staging.value), "Create staging readback texture");
        context.value->CopyResource(staging.value, atlas.texture());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        checked(context.value->Map(staging.value, 0, D3D11_MAP_READ, 0, &mapped), "Map readback");
        const auto* pixels = static_cast<const std::uint8_t*>(mapped.pData);
        bool valid = std::all_of(pixels, pixels + 4, [](auto b) { return b == 255; });
        std::size_t compared = 4;
        for (unsigned row = 0; row < 31; ++row) {
            const auto left = (32u - row) / 2u;
            for (unsigned column = 0; column < 32; ++column) {
                const auto* p = pixels + row * mapped.RowPitch + (4u + column) * 4u;
                const std::uint8_t expected = column >= left && column < left + row ? 255 : 0;
                valid = valid && std::all_of(p, p + 4, [expected](auto b) { return b == expected; });
                compared += 4;
            }
        }
        for (unsigned row = 0; row < 3; ++row) {
            valid = valid && std::memcmp(pixels + (y + row) * mapped.RowPitch + x * 4u, rgba.data() + row * 16u, 16) == 0;
            compared += 16;
        }
        context.value->Unmap(staging.value, 0);
        check(valid, "Actual D3D11 UpdateSubresource/readback mismatch");
        atlas.release();
        const auto bitmap = atlas.allocator().raw_bytes();
        check(atlas.texture() == nullptr && atlas.shader_resource_view() == nullptr &&
              std::all_of(bitmap.data, bitmap.data + bitmap.size, [](auto b) { return b == 0; }), "Release/reset mismatch");
        checked(atlas.initialize(device.value, context.value), "Atlas recreate after release");
        const auto first = atlas.reserve(1, 1);
        check(first.x == 0 && first.y == 0, "Recreated allocator not empty");
        std::cout << "{\"status\":\"PASS\",\"driver\":\"D3D11_WARP\",\"feature_level\":" << static_cast<unsigned>(feature)
                  << ",\"readback_bytes_compared\":" << compared
                  << ",\"scope\":\"Actual D3D11 resource/SRV creation, UpdateSubresource, readback, release/recreate; software WARP, not physical GPU or full UI\"}\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << "atlas_gpu_probe: " << e.what() << '\n'; return 1; }
}
