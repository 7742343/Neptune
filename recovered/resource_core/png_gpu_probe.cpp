#include "atlas_d3d11.hpp"
#include "png_decoder.hpp"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace neptune::resource_core;
namespace {
struct ThrowingPolicy final : FailurePolicy { void fail(const Failure& f) override { throw FailureException(f); } };
void check(bool value, const char* message) { if (!value) { throw std::runtime_error(message); } }
void checked(HRESULT hr, const char* message) { if (FAILED(hr)) { throw std::runtime_error(message); } }
template<class T> struct Com { T* value = nullptr; ~Com() { if (value) { value->Release(); } } };
class RecordingDecoder final : public PngDecoder {
public:
    ReconstructedPngDecoder decoder;
    std::vector<DecodedRgba> images;
    bool decode_rgba8(ByteView png, DecodedRgba& result) override {
        if (!decoder.decode_rgba8(png, result)) { return false; }
        images.push_back(result);
        return true;
    }
};
void write(const std::filesystem::path& path, ByteView bytes) {
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data), static_cast<std::streamsize>(bytes.size));
    check(bool(file), "Evidence write failed");
}
}
int main(int argc, char** argv) {
    try {
        if (argc != 3) { throw std::runtime_error("Usage: png_gpu_probe private-Asserts.dat new-output-directory"); }
        const std::filesystem::path output(argv[2]);
        check(std::filesystem::create_directory(output), "Output must be new");
        std::ifstream input(argv[1], std::ios::binary);
        check(bool(input), "Private archive missing");
        const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
        ThrowingPolicy failures;
        const auto archive = AssertsArchive::parse({bytes.data(), bytes.size()}, failures);
        Com<ID3D11Device> device; Com<ID3D11DeviceContext> context;
        D3D_FEATURE_LEVEL feature{};
        const D3D_FEATURE_LEVEL levels[]{D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
        checked(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 3, D3D11_SDK_VERSION,
                                 &device.value, &feature, &context.value), "WARP device");
        D3D11Atlas atlas(failures);
        checked(atlas.initialize(device.value, context.value), "Atlas initialize");
        const auto builtins = load_builtin_atlas_pixels(atlas);
        check(builtins.white_center_uv[0] == 0.5f / 2048.0f, "Builtin placement");
        TextureIndex index(failures);
        RecordingDecoder decoder;
        const auto summary = load_png_entries(archive, index, decoder, atlas, failures);
        check(summary.png_registered == 534 && summary.non_png_not_handled == 1, "Unexpected actual archive counts");

        D3D11_TEXTURE2D_DESC desc{}; atlas.texture()->GetDesc(&desc);
        desc.Usage = D3D11_USAGE_STAGING; desc.BindFlags = 0; desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        Com<ID3D11Texture2D> staging;
        checked(device.value->CreateTexture2D(&desc, nullptr, &staging.value), "Staging texture");
        context.value->CopyResource(staging.value, atlas.texture());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        checked(context.value->Map(staging.value, 0, D3D11_MAP_READ, 0, &mapped), "Read back actual PNG atlas");
        const auto* pixels = static_cast<const std::uint8_t*>(mapped.pData);
        std::ofstream metadata(output / "textures.tsv");
        std::size_t ordinal = 0, compared = 0, alpha_pixels = 0;
        bool same = true;
        for (const auto& entry : archive.entries()) {
            if (!entry.is_png) { continue; }
            auto& image = decoder.images.at(ordinal);
            const auto* slot = index.lookup(entry.name_hash131);
            check(slot && slot->width == image.width && slot->height == image.height, "PNG index dimensions");
            const auto x = static_cast<unsigned>(slot->u0 * 2048.0f), y = static_cast<unsigned>(slot->v0 * 2048.0f);
            for (std::size_t a = 3; a < image.pixels.size(); a += 4) { alpha_pixels += image.pixels[a] < 60; }
            apply_original_alpha_threshold(image, failures);
            std::vector<std::uint8_t> readback(image.pixels.size());
            const auto stride = std::size_t(image.width) * 4;
            for (std::uint32_t row = 0; row < image.height; ++row) {
                std::memcpy(readback.data() + std::size_t(row) * stride, pixels + std::size_t(y + row) * mapped.RowPitch + x * 4u, stride);
            }
            same = same && readback == image.pixels;
            compared += readback.size();
            write(output / (std::to_string(ordinal) + ".rgba"), {readback.data(), readback.size()});
            metadata << ordinal << '\t' << entry.name << '\t' << image.width << '\t' << image.height << '\t' << x << '\t' << y << '\n';
            ++ordinal;
        }
        context.value->Unmap(staging.value, 0);
        check(same, "Actual 534 PNG upload/readback mismatch");
        check(bool(metadata), "Texture evidence write failed");
        write(output / "texture-index.bin", index.raw_bytes());
        write(output / "atlas-bitmap.bin", atlas.allocator().raw_bytes());
        atlas.release();
        std::cout << "{\"status\":\"PASS\",\"driver\":\"D3D11_WARP\",\"feature_level\":" << static_cast<unsigned>(feature)
                  << ",\"png_registered\":" << summary.png_registered << ",\"non_png_not_handled\":" << summary.non_png_not_handled
                  << ",\"alpha_pixels_cleared\":" << alpha_pixels << ",\"readback_bytes_compared\":" << compared
                  << ",\"scope\":\"Actual PNG decoder -> threshold -> TextureIndex -> CPU allocator -> D3D11 upload/readback; not full UI or physical GPU\"}\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << "png_gpu_probe: " << e.what() << '\n'; return 1; }
}
