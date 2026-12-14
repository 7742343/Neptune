#pragma once
#include "atlas_cpu.hpp"

#if defined(_WIN32)
#include <d3d11.h>

namespace neptune::resource_core {

// Real D3D11 texture/SRV ownership and UpdateSubresource, not a test backend.
// Caller supplies a real initialized device and its immediate context. This
// narrow owner is a reconstruction, not the original whole-renderer lifetime.
class D3D11Atlas final : public AtlasBackend {
public:
    explicit D3D11Atlas(FailurePolicy& failures) noexcept;
    ~D3D11Atlas() override;
    D3D11Atlas(const D3D11Atlas&) = delete;
    D3D11Atlas& operator=(const D3D11Atlas&) = delete;
    HRESULT initialize(ID3D11Device* device, ID3D11DeviceContext* immediate_context) noexcept;
    void release() noexcept;
    AtlasPosition reserve(std::uint16_t width, std::uint16_t height) override;
    void upload(const RgbaUpload& request) override;
    ID3D11Texture2D* texture() const noexcept { return texture_; }
    ID3D11ShaderResourceView* shader_resource_view() const noexcept { return view_; }
    const BitmapAtlasAllocator& allocator() const noexcept { return allocator_; }
private:
    void require_initialized();
    FailurePolicy& failures_;
    BitmapAtlasAllocator allocator_;
    ID3D11DeviceContext* context_ = nullptr;
    ID3D11Texture2D* texture_ = nullptr;
    ID3D11ShaderResourceView* view_ = nullptr;
};

} // namespace neptune::resource_core
#endif
