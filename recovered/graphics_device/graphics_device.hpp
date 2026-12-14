#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include "../shapes/shapes.hpp"
#include "../resource_core/atlas_cpu.hpp"
namespace neptune::graphics {
// Native pointers and capacities recovered from 2D8C88..2D8D50. CPU buffers
// remain in geometry::Buffers; this owner does not copy or move those buffers.
struct State {
    D3D11_VIEWPORT viewport;
    RECT scissor;
    D3D_FEATURE_LEVEL feature_level;
    std::uint32_t reserved;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    IDXGISwapChain* swap_chain;
    ID3D11RenderTargetView* target;
    ID3D11VertexShader* vertex_shader;
    ID3D11PixelShader* pixel_shader;
    ID3D11InputLayout* layout;
    ID3D11Buffer* projection;
    ID3D11BlendState* blend;
    ID3D11DepthStencilState* depth;
    ID3D11RasterizerState* raster;
    ID3D11Texture2D* texture;
    ID3D11ShaderResourceView* view;
    ID3D11SamplerState* sampler;
    ID3D11Buffer* vertices;
    ID3D11Buffer* indices;
    std::uint64_t vertex_capacity,index_capacity;
    std::uint8_t used_warp;
    std::uint8_t reserved_tail[7];
};
static_assert(sizeof(State)==200 && offsetof(State,device)==48 && offsetof(State,vertex_capacity)==176);
struct SystemApi {
    decltype(&CreateDXGIFactory1) create_factory;
    decltype(&D3D11CreateDeviceAndSwapChain) create_device;
    decltype(&MsgWaitForMultipleObjectsEx) wait_messages;
    decltype(&PeekMessageA) peek;
    decltype(&TranslateMessage) translate;
    decltype(&DispatchMessageA) dispatch;
    decltype(&PostQuitMessage) quit;
};
SystemApi windows_system() noexcept;
struct ShaderCode {resource_core::ByteView vertex,pixel;};
struct ArcTables {geometry::Point points[1440];std::uint8_t segments[1440];};
// All COM/system and allocation callbacks are mandatory real dependencies.
// Failed initialization leaves the original partially-created state in place;
// the render-thread owner subsequently invokes release, as in A461C.
bool initialize_pipeline(State&,HWND,const RECT&,const ShaderCode&,const SystemApi&); // 7AEA0..7B612
bool ensure_buffers(State&,const geometry::Buffers&); // 7ACEC
void release(State&,geometry::Buffers&,resource_core::BitmapAtlasAllocator&,const font::RasterMemory&); // 7AAE0
void make_arc_tables(ArcTables&); // 7B635..7B704

// Borrowed view of the exact same texture/allocator owned by the whole renderer.
// It neither creates a second atlas nor adds hidden COM references.
class AtlasView final:public resource_core::AtlasBackend {
public:
    AtlasView(State& s,resource_core::BitmapAtlasAllocator& a):state_(s),allocator_(a){}
    resource_core::AtlasPosition reserve(std::uint16_t,std::uint16_t) override;
    void upload(const resource_core::RgbaUpload&) override;
private:State& state_;resource_core::BitmapAtlasAllocator& allocator_;
};
bool initialize(State&,HWND,const RECT&,const ShaderCode&,const SystemApi&,
                geometry::Buffers&,const font::RasterMemory&,geometry::LineTextures&,
                std::uint32_t* staging,AtlasView&,ArcTables&); // complete 7AEA0
struct SubmitOptions {
    bool transparent_background; // original 2E86BE
    bool draw_flag;              // original 287684, ownership not inferred here
    bool login_mode;             // original 2E81F0
};
void submit(State&,const geometry::Buffers&,SubmitOptions); // A5FB0..A6393
}
