#include "atlas_d3d11.hpp"
#include <exception>

#if defined(_WIN32)
namespace neptune::resource_core {

D3D11Atlas::D3D11Atlas(FailurePolicy& failures) noexcept : failures_(failures), allocator_(failures) {}
D3D11Atlas::~D3D11Atlas() { release(); }

HRESULT D3D11Atlas::initialize(ID3D11Device* device, ID3D11DeviceContext* immediate_context) noexcept {
    release();
    if (device == nullptr || immediate_context == nullptr) { return E_POINTER; }
    // Original creation block in 0x7aea0: 2048^2, 1 mip, 1 array element,
    // DXGI_FORMAT 28, sample count 1, DEFAULT usage, SHADER_RESOURCE bind.
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = 2048; desc.Height = 2048;
    desc.MipLevels = 1; desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    HRESULT result = device->CreateTexture2D(&desc, nullptr, &texture_);
    if (FAILED(result)) { release(); return result; }
    D3D11_SHADER_RESOURCE_VIEW_DESC view_desc{};
    view_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    view_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    view_desc.Texture2D.MipLevels = 1;
    result = device->CreateShaderResourceView(texture_, &view_desc, &view_);
    if (FAILED(result)) { release(); return result; }
    context_ = immediate_context;
    context_->AddRef();
    return S_OK;
}

void D3D11Atlas::release() noexcept {
    allocator_.clear(); // original whole-renderer cleanup starts with 0x8008-byte zeroing.
    if (view_ != nullptr) { view_->Release(); view_ = nullptr; }
    if (texture_ != nullptr) { texture_->Release(); texture_ = nullptr; }
    if (context_ != nullptr) { context_->Release(); context_ = nullptr; }
}

void D3D11Atlas::require_initialized() {
    if (context_ == nullptr || texture_ == nullptr) {
        // Reconstruction integration check, not original UI error/fatal ABI.
        failures_.fail(Failure{FailureKind::atlas_not_initialized, 0x7f1dc, 0, 0});
        std::terminate();
    }
}

AtlasPosition D3D11Atlas::reserve(std::uint16_t width, std::uint16_t height) {
    require_initialized();
    return allocator_.reserve(width, height);
}

void D3D11Atlas::upload(const RgbaUpload& request) {
    require_initialized();
    const auto box = make_original_atlas_box(request.position.x, request.position.y,
                                              request.width, request.height);
    const D3D11_BOX native_box{box.left, box.top, box.front, box.right, box.bottom, box.back};
    // Original vtable slot +0x180 / slot 48: UpdateSubresource returns void.
    context_->UpdateSubresource(texture_, 0, &native_box, request.rgba, request.row_pitch, 0);
}

} // namespace neptune::resource_core
#endif
