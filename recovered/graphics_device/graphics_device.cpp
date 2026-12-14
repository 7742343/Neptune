#include "graphics_device.hpp"
#include "../graphics_math/trig.hpp"
#include <smmintrin.h>
#include <cstring>
#include <limits>
namespace neptune::graphics {
namespace {
template<class T>void drop(T*& p){if(p){p->Release();p=nullptr;}}
std::int64_t difference(const void* a,const void* b){const auto u=reinterpret_cast<std::uintptr_t>(a)-reinterpret_cast<std::uintptr_t>(b);std::int64_t n;std::memcpy(&n,&u,8);return n;}
constexpr GUID factory_iid{0xc1b6694f,0xff09,0x44a9,{0xb0,0x3c,0x77,0x90,0x0a,0x0a,0x1d,0x17}};
constexpr GUID adapter_iid{0x2411e7e1,0x12ac,0x4ccf,{0xbd,0x14,0x97,0x98,0xe8,0x53,0x4d,0xc0}};
constexpr GUID texture_iid{0x6f15aaf2,0xd208,0x4e89,{0x9a,0xb4,0x48,0x95,0x35,0xd3,0x4f,0x9c}};
}
SystemApi windows_system() noexcept {return {CreateDXGIFactory1,D3D11CreateDeviceAndSwapChain,MsgWaitForMultipleObjectsEx,PeekMessageA,TranslateMessage,DispatchMessageA,PostQuitMessage};}
bool ensure_buffers(State& s,const geometry::Buffers& b){
    const auto vertices=static_cast<std::uint64_t>(difference(b.vertex_end,b.vertex_base)/20);
    if(s.vertex_capacity<vertices){
        if(s.vertices){ID3D11Buffer* empty=nullptr;const UINT zero=0;s.context->IASetVertexBuffers(0,1,&empty,&zero,&zero);drop(s.vertices);}
        D3D11_BUFFER_DESC d{};d.ByteWidth=static_cast<UINT>(vertices)*20u;d.Usage=D3D11_USAGE_DYNAMIC;d.BindFlags=D3D11_BIND_VERTEX_BUFFER;d.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        if(FAILED(s.device->CreateBuffer(&d,nullptr,&s.vertices)))return false;
        s.vertex_capacity=vertices;
    }
    const auto indices=static_cast<std::uint64_t>(difference(b.index_end,b.index_base)>>2);
    if(s.index_capacity<indices){
        if(s.indices){s.context->IASetIndexBuffer(nullptr,DXGI_FORMAT_UNKNOWN,0);drop(s.indices);}
        D3D11_BUFFER_DESC d{};d.ByteWidth=static_cast<UINT>(indices)*4u;d.Usage=D3D11_USAGE_DYNAMIC;d.BindFlags=D3D11_BIND_INDEX_BUFFER;d.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        if(FAILED(s.device->CreateBuffer(&d,nullptr,&s.indices)))return false;
        s.index_capacity=indices;
    }
    return true;
}
void release(State& s,geometry::Buffers& b,resource_core::BitmapAtlasAllocator& allocator,const font::RasterMemory& memory){
    allocator.clear();drop(s.indices);drop(s.vertices);
    if(b.vertex_base){memory.release(memory.user,b.vertex_base);b.vertex_base=nullptr;}
    if(b.index_base){memory.release(memory.user,b.index_base);b.index_base=nullptr;}
    s.vertex_capacity=0;s.index_capacity=0;b.vertex_cursor=nullptr;b.index_cursor=nullptr;b.vertex_end=nullptr;b.index_end=nullptr;
    drop(s.sampler);drop(s.view);drop(s.texture);drop(s.raster);drop(s.depth);drop(s.blend);drop(s.projection);drop(s.layout);drop(s.pixel_shader);drop(s.vertex_shader);drop(s.target);drop(s.context);drop(s.device);drop(s.swap_chain);
    // White UV, normals, path, feature level, viewport and WARP flag are not
    // reset by 7AAE0. Their other owners/lifetimes must not be silently erased.
}
bool initialize_pipeline(State& s,HWND hwnd,const RECT& rect,const ShaderCode& shaders,const SystemApi& api){
    const auto width=static_cast<LONG>(static_cast<ULONG>(rect.right)-static_cast<ULONG>(rect.left));
    const auto height=static_cast<LONG>(static_cast<ULONG>(rect.bottom)-static_cast<ULONG>(rect.top));
    const float fw=static_cast<float>(width),fh=static_cast<float>(height);
    s.viewport={0,0,fw,fh,0,1};s.scissor={0,0,width,height};
    DXGI_SWAP_CHAIN_DESC swap{};swap.BufferDesc.Width=static_cast<UINT>(width);swap.BufferDesc.Height=static_cast<UINT>(height);
    swap.BufferDesc.RefreshRate={60,1};swap.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;swap.SampleDesc.Count=1;
    swap.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;swap.BufferCount=2;swap.OutputWindow=hwnd;swap.Windowed=TRUE;swap.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;swap.Flags=DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_1,D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1,D3D_FEATURE_LEVEL_10_0};
    IDXGIFactory6* factory=nullptr;IDXGIAdapter1* adapter=nullptr;
    if(SUCCEEDED(api.create_factory(factory_iid,reinterpret_cast<void**>(&factory))) && factory){
        IDXGIAdapter1* selected=nullptr;const auto status=factory->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,adapter_iid,reinterpret_cast<void**>(&selected));factory->Release();
        if(SUCCEEDED(status) && selected){DXGI_ADAPTER_DESC description;selected->GetDesc(&description);adapter=selected;}
    }
    bool created=false;
    for(unsigned attempt=0;attempt<30;++attempt){
        const auto status=api.create_device(adapter,adapter?D3D_DRIVER_TYPE_UNKNOWN:D3D_DRIVER_TYPE_HARDWARE,nullptr,0,levels,4,D3D11_SDK_VERSION,&swap,&s.swap_chain,&s.device,&s.feature_level,&s.context);
        if(SUCCEEDED(status)){s.used_warp=0;created=true;break;}
        const auto code=static_cast<std::uint32_t>(status);
        if(code+0x7785fffbu>2u && code!=0x887a0020u && code!=0x80004005u)break;
        api.wait_messages(0,nullptr,200,0x1cff,4);MSG message;
        while(api.peek(&message,nullptr,0,0,PM_REMOVE)){
            if(message.message==WM_QUIT){api.quit(static_cast<int>(message.wParam));if(adapter)adapter->Release();return false;}
            api.translate(&message);api.dispatch(&message);
        }
    }
    if(!created){
        const auto status=api.create_device(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,levels,4,D3D11_SDK_VERSION,&swap,&s.swap_chain,&s.device,&s.feature_level,&s.context);
        if(FAILED(status)){if(adapter)adapter->Release();return false;}
        s.used_warp=1;
    }
    if(adapter)adapter->Release();
    ID3D11Texture2D* backbuffer;
    if(FAILED(s.swap_chain->GetBuffer(0,texture_iid,reinterpret_cast<void**>(&backbuffer))))return false;
    // As in the original, RTV failure returns before releasing this temporary.
    // Do not assert a leak-free original failure path where the evidence differs.
    if(FAILED(s.device->CreateRenderTargetView(backbuffer,nullptr,&s.target)))return false;
    backbuffer->Release();
    if(FAILED(s.device->CreateVertexShader(shaders.vertex.data,shaders.vertex.size,nullptr,&s.vertex_shader)))return false;
    if(FAILED(s.device->CreatePixelShader(shaders.pixel.data,shaders.pixel.size,nullptr,&s.pixel_shader)))return false;
    const D3D11_INPUT_ELEMENT_DESC inputs[]={{"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},{"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,16,D3D11_INPUT_PER_VERTEX_DATA,0}};
    if(FAILED(s.device->CreateInputLayout(inputs,3,shaders.vertex.data,shaders.vertex.size,&s.layout)))return false;
    float projection[16]{};projection[0]=2.0f/(fw-0.0f);projection[5]=2.0f/(0.0f-fh);projection[12]=(fw+0.0f)/(0.0f-fw);projection[13]=(fh+0.0f)/(fh-0.0f);projection[15]=1.0f;
    D3D11_BUFFER_DESC buffer{};buffer.ByteWidth=64;buffer.Usage=D3D11_USAGE_IMMUTABLE;buffer.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SUBRESOURCE_DATA data{};data.pSysMem=projection;if(FAILED(s.device->CreateBuffer(&buffer,&data,&s.projection)))return false;
    D3D11_BLEND_DESC blend{};auto& target=blend.RenderTarget[0];target.BlendEnable=TRUE;target.SrcBlend=D3D11_BLEND_SRC_ALPHA;target.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;target.BlendOp=D3D11_BLEND_OP_ADD;target.SrcBlendAlpha=D3D11_BLEND_ONE;target.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;target.BlendOpAlpha=D3D11_BLEND_OP_ADD;target.RenderTargetWriteMask=15;
    if(FAILED(s.device->CreateBlendState(&blend,&s.blend)))return false;
    D3D11_DEPTH_STENCIL_DESC depth{};depth.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;depth.DepthFunc=D3D11_COMPARISON_ALWAYS;
    depth.FrontFace={D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_KEEP,D3D11_COMPARISON_ALWAYS};depth.BackFace=depth.FrontFace;
    if(FAILED(s.device->CreateDepthStencilState(&depth,&s.depth)))return false;
    D3D11_RASTERIZER_DESC raster{};raster.FillMode=D3D11_FILL_SOLID;raster.CullMode=D3D11_CULL_NONE;raster.DepthClipEnable=TRUE;raster.ScissorEnable=TRUE;
    if(FAILED(s.device->CreateRasterizerState(&raster,&s.raster)))return false;
    D3D11_TEXTURE2D_DESC texture{};texture.Width=2048;texture.Height=2048;texture.MipLevels=1;texture.ArraySize=1;texture.Format=DXGI_FORMAT_R8G8B8A8_UNORM;texture.SampleDesc.Count=1;texture.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    if(FAILED(s.device->CreateTexture2D(&texture,nullptr,&s.texture)))return false;
    D3D11_SHADER_RESOURCE_VIEW_DESC view{};view.Format=DXGI_FORMAT_R8G8B8A8_UNORM;view.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;view.Texture2D.MipLevels=1;
    if(FAILED(s.device->CreateShaderResourceView(s.texture,&view,&s.view)))return false;
    D3D11_SAMPLER_DESC sampler{};sampler.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sampler.AddressU=D3D11_TEXTURE_ADDRESS_CLAMP;sampler.AddressV=D3D11_TEXTURE_ADDRESS_CLAMP;sampler.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sampler.MaxAnisotropy=1;sampler.ComparisonFunc=D3D11_COMPARISON_ALWAYS;
    for(float& color:sampler.BorderColor)color=1.0f;
    sampler.MinLOD=-std::numeric_limits<float>::max();sampler.MaxLOD=std::numeric_limits<float>::max();
    return SUCCEEDED(s.device->CreateSamplerState(&sampler,&s.sampler));
}
resource_core::AtlasPosition AtlasView::reserve(std::uint16_t w,std::uint16_t h){return allocator_.reserve(w,h);}
void AtlasView::upload(const resource_core::RgbaUpload& upload){
    const auto b=resource_core::make_original_atlas_box(upload.position.x,upload.position.y,upload.width,upload.height);
    const D3D11_BOX box{b.left,b.top,b.front,b.right,b.bottom,b.back};state_.context->UpdateSubresource(state_.texture,0,&box,upload.rgba,upload.row_pitch,0);
}
void make_arc_tables(ArcTables& tables){
    for(int i=0;i<1440;++i){const auto angle=(static_cast<float>(i)*6.2831854820251465f)/1440.0f;tables.points[i]={graphics_math::cosine(angle),graphics_math::sine(angle)};}
    tables.segments[0]=4;
    for(int i=1;i<1440;++i){const auto radius=static_cast<float>(i);const float angle=geometry::arc_acos(1.0f-0.12f/radius);const auto rounded=_mm_round_ps(_mm_set_ss(3.1415927410125732f/angle),10);const auto count=((_mm_cvttss_si32(rounded)+1)/2)*2;tables.segments[i]=static_cast<std::uint8_t>(count<4?4:count>512?512:count);}
}
bool initialize(State& s,HWND hwnd,const RECT& rect,const ShaderCode& shaders,const SystemApi& api,geometry::Buffers& b,const font::RasterMemory& memory,geometry::LineTextures& lines,std::uint32_t* staging,AtlasView& atlas,ArcTables& arcs){
    if(!initialize_pipeline(s,hwnd,rect,shaders,api))return false;
    geometry::reserve(b,memory,1,1,nullptr,nullptr);if(!ensure_buffers(s,b))return false;
    geometry::initialize_line_textures(b,lines,staging,atlas);make_arc_tables(arcs);return true;
}
}
