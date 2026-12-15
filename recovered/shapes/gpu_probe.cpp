// Integration test, NOT the original application's main window or UI.
// Uses the recovered font, geometry and notifications with actual Win32/D3D11.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "shapes.hpp"
#include "../text_geometry/notification_binding.hpp"
#include "../resource_core/atlas_d3d11.hpp"
#include <windows.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
namespace F=neptune::font;namespace G=neptune::geometry;namespace N=neptune::notifications;namespace R=neptune::resource_core;
namespace {
unsigned checks=0;
void check(bool ok,const char* reason){++checks;if(!ok)throw std::runtime_error(reason);}
void hr(HRESULT value,const char* reason){check(SUCCEEDED(value),reason);}
template<class T>struct Com{T* p=nullptr;~Com(){if(p)p->Release();}};
struct Heap{
    std::map<void*,std::size_t> active;std::size_t allocations=0,releases=0;
    static void* allocate(void* context,std::size_t n){auto& h=*static_cast<Heap*>(context);auto* p=HeapAlloc(GetProcessHeap(),0,n);if(!p)throw std::bad_alloc();std::memset(p,0xa5,n);h.active.emplace(p,n);++h.allocations;return p;}
    static void release(void* context,void* p){if(!p)return;auto& h=*static_cast<Heap*>(context);check(h.active.erase(p)==1,"Foreign/duplicate release");check(HeapFree(GetProcessHeap(),0,p)!=0,"HeapFree");++h.releases;}
    static void fail(void*,const char* reason){throw std::runtime_error(reason);}
    F::RasterMemory api(){return {this,allocate,release,fail};}
    ~Heap(){for(auto x:active)HeapFree(GetProcessHeap(),0,x.first);}
};
struct Policy final:R::FailurePolicy{void fail(const R::Failure&) override{throw std::runtime_error("Atlas failure");}};
struct CountAtlas final:R::AtlasBackend{
    R::D3D11Atlas& real;unsigned uploads=0;explicit CountAtlas(R::D3D11Atlas& a):real(a){}
    R::AtlasPosition reserve(std::uint16_t w,std::uint16_t h) override{return real.reserve(w,h);}
    void upload(const R::RgbaUpload& r) override{real.upload(r);++uploads;}
};
std::vector<std::uint8_t> read(const char* path){std::ifstream f(path,std::ios::binary);check(bool(f),"Input file");return {(std::istreambuf_iterator<char>(f)),{}};}
std::uint16_t be16(const std::vector<std::uint8_t>& b,std::size_t o){return static_cast<std::uint16_t>((unsigned(b.at(o))<<8)|b.at(o+1));}
std::uint32_t be32(const std::vector<std::uint8_t>& b,std::size_t o){return (std::uint32_t(be16(b,o))<<16)|be16(b,o+2);}
F::Header header(const std::vector<std::uint8_t>& b){std::map<std::string,std::uint32_t> t;for(unsigned i=0;i<be16(b,4);++i){auto o=12+i*16;t[std::string(reinterpret_cast<const char*>(b.data()+o),4)]=be32(b,o+8);}return {b.data(),0,static_cast<std::uint32_t>(b.size()),t.at("cmap"),t.at("head"),t.at("hhea"),t.at("hmtx"),t.at("glyf"),t.at("loca"),be16(b,t.at("head")+18),be16(b,t.at("head")+50),be16(b,t.at("hhea")+34),0};}
void compile(const std::string& path,const char* profile,ID3DBlob** result){const auto source=read(path.c_str());Com<ID3DBlob> errors;auto status=D3DCompile(source.data(),source.size(),path.c_str(),nullptr,nullptr,"main",profile,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,result,&errors.p);if(FAILED(status)&&errors.p)std::cerr<<static_cast<const char*>(errors.p->GetBufferPointer());hr(status,"Compile recovered HLSL");}
}
int main(int argc,char** argv){try{
    check(argc==4,"Usage: shape_gpu_probe font.ttf shader_directory output.ppm");
    const auto font=read(argv[1]);check(font.size()==9268740,"Original font size");
    Com<ID3D11Device> dev;Com<ID3D11DeviceContext> ctx;D3D_FEATURE_LEVEL level;
    hr(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&dev.p,&level,&ctx.p),"Create WARP device");
    Policy policy;R::D3D11Atlas atlas(policy);hr(atlas.initialize(dev.p,ctx.p),"Initialize original atlas");CountAtlas counted(atlas);
    Heap heap;auto memory=heap.api();auto alloc=[&](std::size_t n){return memory.allocate(memory.user,n);};
    F::RasterContext raster{};raster.header=header(font);raster.point_capacity=0x200;raster.curve_capacity=0x2aa;raster.edge_capacity=0x400;raster.coverage_capacity=0x3000;
    raster.points=static_cast<F::Point*>(alloc(0x2000));raster.curves=static_cast<F::Curve*>(alloc(0xffc));raster.edges=static_cast<F::Edge*>(alloc(0x1000));raster.coverage=static_cast<F::Coverage*>(alloc(0x30000));raster.scratch=static_cast<std::uint8_t*>(alloc(0x20000));
    auto* groups=static_cast<F::FontGroup*>(alloc(512*96));std::memset(groups,0,512*96);std::uint32_t staging[1024]{};F::FontCache cache{groups,&raster,staging,memory,&counted};
    G::Point path[1440]{};G::Buffers geometry{};geometry.path=path;G::LineTextures lines{};G::initialize_line_textures(geometry,lines,staging,counted);G::TextScratch scratch{};scratch.now=12345678;scratch.clock_divisor=10000;
    G::rectangle(geometry,memory,{14,14},{626,304},0xff261f18,14,0xf0);
    G::text(geometry,cache,scratch,{28,22},0xfff6e6c9,0xff000000,0,24,u"2D geometry",0,0x200);
    G::text(geometry,cache,scratch,{28,62},0xffedcf93,0,0,18,u"Integer and fractional strokes  /  textures and fills",0,0);
    for(unsigned n=0;n<8;++n){
        const float y=98.0f+n*23.0f,width=1.0f+n*0.5f;
        G::line(geometry,memory,lines,{28,y},{220,y+6},0xff7bc8f4,width);
    }
    const G::Point triangle[]={{270,110},{332,150},{260,178}};
    G::triangle_fill(geometry,memory,triangle,0xbbe0b060);
    G::triangle_stroke(geometry,memory,lines,triangle,0xffecc9a3,2.5f);
    const G::Point four[]={{360,112},{410,104},{424,174},{345,164}};
    G::quad_fill(geometry,memory,four,0xbb8cbb73);G::quad_stroke(geometry,memory,lines,four,0xffb9e6a4,3.0f);
    G::rectangle_stroke(geometry,memory,lines,{250,220},{425,280},0xffda9eb7,13,0xf0,2.5f);
    const auto tile=counted.reserve(32,32);std::uint32_t tile_pixels[32*32];
    for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x)tile_pixels[y*32+x]=0xff000000|(x*8)|(y*8<<8)|0x800000;
    counted.upload({tile,32,32,reinterpret_cast<const std::uint8_t*>(tile_pixels),128});
    const G::Point uvlo{tile.x/2048.0f,tile.y/2048.0f},uvhi{(tile.x+32)/2048.0f,(tile.y+32)/2048.0f};
    G::image_rectangle(geometry,memory,{460,104},{596,184},uvlo,uvhi,0xffffffff,16,0xf0);
    const G::Point quad[]={{456,228},{580,208},{604,272},{478,292}},uvs[]={uvlo,{uvhi.x,uvlo.y},uvhi,{uvlo.x,uvhi.y}};
    G::arbitrary_quad(geometry,memory,quad,uvs,0xffffffff);
    const std::uint32_t triangle_indices[]={0,1,2};G::triangle_edges(geometry,memory,triangle,triangle_indices,3,0xffe8f0ff,0.5f);
    N::State notifications;notifications.now=10000000;N::MemoryApi notification_memory{&heap,[](void* p,std::size_t n){return static_cast<char16_t*>(Heap::allocate(p,n));},[](void* p,char16_t* q){Heap::release(p,q);},[](void*,std::uint32_t ms){Sleep(ms);}};
    N::push(notifications,notification_memory,u"\u7ed8\u56fe\u6d4b\u8bd5 / render preview",nullptr);
    G::NotificationBinding binding{&geometry,&cache,&scratch};const auto graphics=G::notification_renderer(binding);
    const auto vertices_before=geometry.vertex_cursor-geometry.vertex_base;
    N::render(notifications,notification_memory,{620,16,18,0xfff0e8da,0xff392e25},graphics);
    check(geometry.vertex_cursor-geometry.vertex_base>vertices_before,"Notifications produce real geometry");
    const auto vertex_count=geometry.vertex_cursor-geometry.vertex_base,index_count=geometry.index_cursor-geometry.index_base;
    check(vertex_count>0 && index_count>0,"Geometry exists");for(auto* p=geometry.index_base;p<geometry.index_cursor;++p)check(*p<static_cast<std::uint32_t>(vertex_count),"Index range");
    const std::vector<G::Vertex> first_vertices(geometry.vertex_base,geometry.vertex_cursor);
    const std::vector<std::uint32_t> first_indices(geometry.index_base,geometry.index_cursor);
    // Actual same geometry consumed by D3D11, using the recovered HLSL and original pipeline states.
    Com<ID3DBlob> vs,ps;compile(std::string(argv[2])+"\\ui_vertex.hlsl","vs_4_0",&vs.p);compile(std::string(argv[2])+"\\ui_pixel.hlsl","ps_4_0",&ps.p);
    Com<ID3D11VertexShader> vertex_shader;Com<ID3D11PixelShader> pixel_shader;Com<ID3D11InputLayout> layout;
    hr(dev.p->CreateVertexShader(vs.p->GetBufferPointer(),vs.p->GetBufferSize(),nullptr,&vertex_shader.p),"Vertex shader");hr(dev.p->CreatePixelShader(ps.p->GetBufferPointer(),ps.p->GetBufferSize(),nullptr,&pixel_shader.p),"Pixel shader");
    const D3D11_INPUT_ELEMENT_DESC elements[]={{"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},{"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,16,D3D11_INPUT_PER_VERTEX_DATA,0}};
    hr(dev.p->CreateInputLayout(elements,3,vs.p->GetBufferPointer(),vs.p->GetBufferSize(),&layout.p),"Original vertex layout");
    auto make_buffer=[&](const void* data,UINT bytes,UINT bind,ID3D11Buffer** out){D3D11_BUFFER_DESC desc{};desc.ByteWidth=bytes;desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=bind;D3D11_SUBRESOURCE_DATA initial{};initial.pSysMem=data;hr(dev.p->CreateBuffer(&desc,&initial,out),"Create graphics buffer");};
    Com<ID3D11Buffer> vertices,indices,projection;make_buffer(first_vertices.data(),static_cast<UINT>(first_vertices.size()*sizeof(G::Vertex)),D3D11_BIND_VERTEX_BUFFER,&vertices.p);make_buffer(first_indices.data(),static_cast<UINT>(first_indices.size()*4),D3D11_BIND_INDEX_BUFFER,&indices.p);
    const float matrix[16]={2.0f/640,0,0,0,0,-2.0f/320,0,0,0,0,0,0,-1,1,0,1};make_buffer(matrix,sizeof(matrix),D3D11_BIND_CONSTANT_BUFFER,&projection.p);
    D3D11_BLEND_DESC blend{};auto& rt=blend.RenderTarget[0];rt.BlendEnable=TRUE;rt.SrcBlend=D3D11_BLEND_SRC_ALPHA;rt.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;rt.BlendOp=D3D11_BLEND_OP_ADD;rt.SrcBlendAlpha=D3D11_BLEND_ONE;rt.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;rt.BlendOpAlpha=D3D11_BLEND_OP_ADD;rt.RenderTargetWriteMask=15;
    Com<ID3D11BlendState> blend_state;hr(dev.p->CreateBlendState(&blend,&blend_state.p),"Original blend state");
    D3D11_RASTERIZER_DESC rs{};rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;rs.ScissorEnable=TRUE;Com<ID3D11RasterizerState> raster_state;hr(dev.p->CreateRasterizerState(&rs,&raster_state.p),"Original raster state");
    D3D11_DEPTH_STENCIL_DESC ds{};ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;ds.DepthFunc=D3D11_COMPARISON_ALWAYS;ds.FrontFace={D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_KEEP,D3D11_COMPARISON_ALWAYS};ds.BackFace=ds.FrontFace;Com<ID3D11DepthStencilState> depth_state;hr(dev.p->CreateDepthStencilState(&ds,&depth_state.p),"Depth state");
    D3D11_SAMPLER_DESC sampler{};sampler.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sampler.MaxAnisotropy=1;sampler.ComparisonFunc=D3D11_COMPARISON_ALWAYS;for(float& x:sampler.BorderColor)x=1.0f;sampler.MinLOD=-3.402823466e38f;sampler.MaxLOD=3.402823466e38f;
    Com<ID3D11SamplerState> sampler_state;hr(dev.p->CreateSamplerState(&sampler,&sampler_state.p),"Original sampler");
    D3D11_TEXTURE2D_DESC desc{};desc.Width=640;desc.Height=320;desc.MipLevels=desc.ArraySize=1;desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.SampleDesc.Count=1;desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    Com<ID3D11Texture2D> target,readback;Com<ID3D11RenderTargetView> view;hr(dev.p->CreateTexture2D(&desc,nullptr,&target.p),"Render texture");hr(dev.p->CreateRenderTargetView(target.p,nullptr,&view.p),"Render target view");
    desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;hr(dev.p->CreateTexture2D(&desc,nullptr,&readback.p),"Readback texture");
    const UINT stride=20,offset=0;const D3D11_VIEWPORT viewport{0,0,640,320,0,1};const D3D11_RECT scissor{0,0,640,320};const float blend_factors[4]={0,0,0,0};auto* texture_view=atlas.shader_resource_view();
    ctx.p->OMSetRenderTargets(1,&view.p,nullptr);ctx.p->OMSetBlendState(blend_state.p,blend_factors,~0u);ctx.p->OMSetDepthStencilState(depth_state.p,0);ctx.p->RSSetState(raster_state.p);ctx.p->RSSetViewports(1,&viewport);ctx.p->RSSetScissorRects(1,&scissor);
    ctx.p->IASetInputLayout(layout.p);ctx.p->IASetVertexBuffers(0,1,&vertices.p,&stride,&offset);ctx.p->IASetIndexBuffer(indices.p,DXGI_FORMAT_R32_UINT,0);ctx.p->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);ctx.p->VSSetShader(vertex_shader.p,nullptr,0);ctx.p->VSSetConstantBuffers(0,1,&projection.p);ctx.p->PSSetShader(pixel_shader.p,nullptr,0);ctx.p->PSSetShaderResources(0,1,&texture_view);ctx.p->PSSetSamplers(0,1,&sampler_state.p);
    auto draw=[&](){const float clear[4]={0,0,0,0};ctx.p->ClearRenderTargetView(view.p,clear);ctx.p->DrawIndexed(static_cast<UINT>(index_count),0,0);ctx.p->CopyResource(readback.p,target.p);D3D11_MAPPED_SUBRESOURCE mapped{};hr(ctx.p->Map(readback.p,0,D3D11_MAP_READ,0,&mapped),"Readback pixels");std::vector<std::uint8_t> out(640*320*4);for(unsigned y=0;y<320;++y)std::memcpy(out.data()+y*640*4,static_cast<const std::uint8_t*>(mapped.pData)+y*mapped.RowPitch,640*4);ctx.p->Unmap(readback.p,0);return out;};
    const auto image=draw();check(image==draw(),"Repeated draw byte-identical readback");std::size_t nonzero=0;for(std::size_t i=3;i<image.size();i+=4)if(image[i])++nonzero;check(nonzero>10000,"Visible pixels");
    // The background alone covers most of the frame. Also verify the primitives themselves.
    const auto pixel = [&](unsigned x, unsigned y) { return image.data() + (640*y+x)*4; };
    check(pixel(100,100)[0] > 80 && pixel(100,261)[0] > 200, "Integer and fractional strokes");
    check(pixel(300,145)[2] > 140 && pixel(380,140)[1] > 120, "Triangle and quad fills");
    check(pixel(250,245)[2] > 180 && pixel(360,230)[2] < 60, "Hollow rectangle");
    check(pixel(461,105)[2] < 60 && pixel(525,140)[2] > 100 &&
          pixel(590,163)[0] > pixel(470,107)[0] + 100, "Rounded image and gradient");
    check(pixel(515,272)[1] > pixel(480,235)[1] + 100, "Mapped quad");
    std::ofstream ppm(argv[3],std::ios::binary);check(bool(ppm),"Image output");ppm<<"P6\n640 320\n255\n";for(std::size_t i=0;i<image.size();i+=4)ppm.write(reinterpret_cast<const char*>(image.data()+i),3);ppm.close();check(bool(ppm),"Image write");
    notifications.now+=0x5f60810ULL;const auto prior_count=geometry.vertex_cursor-geometry.vertex_base;N::render(notifications,notification_memory,{620,16,18,0xfff0e8da,0xff392e25},graphics);check(notifications.allocated==0,"Notification expiry releases text");check(geometry.vertex_cursor-geometry.vertex_base==prior_count,"Expired notification emits no geometry");
    for(unsigned i=0;i<512;++i)if(groups[i].occupied){memory.release(memory.user,groups[i].glyphs);memory.release(memory.user,groups[i].bitmap);}
    for(void* p:{static_cast<void*>(groups),static_cast<void*>(raster.points),static_cast<void*>(raster.curves),static_cast<void*>(raster.edges),static_cast<void*>(raster.coverage),static_cast<void*>(raster.scratch),static_cast<void*>(geometry.vertex_base),static_cast<void*>(geometry.index_base),static_cast<void*>(geometry.normals),static_cast<void*>(scratch.glyphs)})memory.release(memory.user,p);
    check(heap.active.empty(),"All test-owned allocations released");ctx.p->ClearState();
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"vertices\":"<<vertex_count<<",\"indices\":"<<index_count<<",\"atlas_uploads\":"<<counted.uploads<<",\"nontransparent_pixels\":"<<nonzero<<",\"readback_bytes_per_frame\":"<<image.size()<<",\"frames_compared\":2,\"heap_allocations\":"<<heap.allocations<<",\"heap_releases\":"<<heap.releases<<",\"notification_real_consumers\":true,\"original_line_texture\":true,\"driver\":\"D3D11_WARP\",\"whole_application\":false,\"physical_gpu\":false}\n";
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
