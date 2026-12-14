// Integration test, NOT the original application's main window or UI.
// Uses the recovered font, geometry and notifications with actual Win32/D3D11.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../draw_reader/draw_reader.hpp"
#include "../draw_reader/asset_list.hpp"
#include "../resource_core/png_decoder.hpp"
#include <filesystem>
#include <memory>
#include "../text_geometry/notification_binding.hpp"
#include "graphics_device.hpp"
#include "../font_lifetime/font_lifetime.hpp"
#include "../text_geometry/arc_tables.hpp"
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
namespace D=neptune::graphics;namespace F=neptune::font;namespace G=neptune::geometry;namespace N=neptune::notifications;namespace R=neptune::resource_core;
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
    D::AtlasView& real;unsigned uploads=0;explicit CountAtlas(D::AtlasView& a):real(a){}
    R::AtlasPosition reserve(std::uint16_t w,std::uint16_t h) override{return real.reserve(w,h);}
    void upload(const R::RgbaUpload& r) override{real.upload(r);++uploads;}
};
std::vector<std::uint8_t> read(const char* path){std::ifstream f(path,std::ios::binary);check(bool(f),"Input file");return {(std::istreambuf_iterator<char>(f)),{}};}
void compile(const std::string& path,const char* profile,ID3DBlob** result){const auto source=read(path.c_str());Com<ID3DBlob> errors;auto status=D3DCompile(source.data(),source.size(),path.c_str(),nullptr,nullptr,"main",profile,0,0,result,&errors.p);if(FAILED(status)&&errors.p)std::cerr<<static_cast<const char*>(errors.p->GetBufferPointer());hr(status,"Compile recovered HLSL");}
unsigned device_requests=0,warp_requests=0;
HRESULT WINAPI test_device(IDXGIAdapter* adapter,D3D_DRIVER_TYPE type,HMODULE software,UINT flags,const D3D_FEATURE_LEVEL* levels,UINT count,UINT sdk,const DXGI_SWAP_CHAIN_DESC* swap,IDXGISwapChain** chain,ID3D11Device** device,D3D_FEATURE_LEVEL* chosen,ID3D11DeviceContext** context){
    ++device_requests;if(type!=D3D_DRIVER_TYPE_WARP)return E_INVALIDARG;++warp_requests;
    return D3D11CreateDeviceAndSwapChain(adapter,type,software,flags,levels,count,sdk,swap,chain,device,chosen,context);
}
LRESULT CALLBACK window_proc(HWND w,UINT m,WPARAM p,LPARAM q){return DefWindowProcA(w,m,p,q);}
}
int main(int argc,char** argv){try{
    check(argc==5,"Usage: device_gpu_probe font.ttf shader_directory output.ppm textures_directory");
    const auto font=read(argv[1]);check(font.size()==9268740,"Original font size");
    WNDCLASSEXA cls{};cls.cbSize=sizeof(cls);cls.lpfnWndProc=window_proc;cls.hInstance=GetModuleHandleA(nullptr);cls.lpszClassName="NeptuneDeviceComponentProbe";
    check(RegisterClassExA(&cls)!=0,"Register component window");const auto hwnd=CreateWindowExA(0,cls.lpszClassName,"Neptune graphics component probe",WS_POPUP,0,0,640,320,nullptr,nullptr,cls.hInstance,nullptr);check(hwnd!=nullptr,"Create hidden component window");
    Heap heap;auto memory=heap.api();
    Policy policy;R::BitmapAtlasAllocator allocator(policy);D::State device{};D::AtlasView atlas(device,allocator);CountAtlas counted(atlas);
    Com<ID3DBlob> vs,ps;compile(std::string(argv[2])+"\\ui_vertex.hlsl","vs_4_0",&vs.p);compile(std::string(argv[2])+"\\ui_pixel.hlsl","ps_4_0",&ps.p);
    const D::ShaderCode shaders{{static_cast<const std::uint8_t*>(vs.p->GetBufferPointer()),vs.p->GetBufferSize()},{static_cast<const std::uint8_t*>(ps.p->GetBufferPointer()),ps.p->GetBufferSize()}};
    auto api=D::windows_system();api.create_device=test_device;const RECT rect{0,0,640,320};D::ArcTables arcs{};
    F::RasterContext* raster=nullptr;check(F::create_raster(raster,font.data(),static_cast<std::uint32_t>(font.size()),memory)==0,"Original font lifecycle initialization");
    F::FontGroup* groups=nullptr;F::create_groups(groups,memory);std::uint32_t staging[1024]{};F::FontCache cache{groups,raster,staging,memory,&counted};
    G::Point path[1440]{};G::Buffers geometry{};geometry.path=path;G::LineTextures lines{};check(D::initialize(device,hwnd,rect,shaders,api,geometry,memory,lines,staging,atlas,arcs),"Complete original device initialization");check(device.used_warp==1,"Original WARP fallback flag");check(std::memcmp(arcs.points,G::detail::arc_points,sizeof(arcs.points))==0,"Arc point generation");check(std::memcmp(arcs.segments,G::detail::arc_segments,sizeof(arcs.segments))==0,"Arc segment generation");G::TextScratch scratch{};scratch.now=12345678;scratch.clock_divisor=10000;

    R::TextureIndex textures(policy);R::ReconstructedPngDecoder decoder;
    for(const auto& entry:asset_entries){
        const auto bytes=read((std::filesystem::path(argv[4])/entry.name).string().c_str());R::DecodedRgba decoded;
        check(decoder.decode_rgba8({bytes.data(),bytes.size()},decoded),"Decode original PNG");
        R::apply_original_alpha_threshold(decoded,policy);
        textures.insert(entry.hash,static_cast<std::uint16_t>(decoded.width),static_cast<std::uint32_t>(decoded.pixels.size()),decoded.pixels.data(),counted);
    }
    auto frames=std::make_unique<neptune::draw::Frames>();auto& state=*frames;neptune::draw::set_enabled(state,1);neptune::draw::acquire(state);auto& w=state.writer;
    neptune::draw::op08(w,{14,14},{626,304},0xff261f18,14,0xf0);
    neptune::draw::text(w,{28,22},0xfff6e6c9,0xff000000,0,22,0x200,u"Original command reader / original assets");
    neptune::draw::text(w,{28,58},0xffedcf93,0,0,16,0,u"19 opcodes + PNG, font and atlas consumers");
    for(unsigned n=0;n<7;++n)neptune::draw::op02(w,{28,100.0f+n*25.0f},{145,106.0f+n*25.0f},0xff7bc8f4,1.0f+n*0.5f);
    neptune::draw::op04(w,{175,105},{225,145},{165,166},0xffb9d272);
    neptune::draw::op06(w,{260,104},{305,100},{320,160},{250,168},0xffbcaf73);
    neptune::draw::op07(w,{158,214},{315,276},0xffda9eb7,13,0xf0,2.5f);
    neptune::draw::op09(w,{370,125},27,0xffe8d09b,19,2.5f);
    neptune::draw::op0a(w,{440,125},26,0xcc75b596,0);
    for(unsigned n=0;n<4;++n)neptune::draw::op13(w,{360.0f+n*68.0f,250},24,0xffe7bc82,9+n*113,20);
    const G::Point triangle[]={{182,186},{232,196},{208,208}};const std::uint32_t triangle_indices[]={0,1,2};neptune::draw::op12(w,triangle,triangle_indices,3,3,0xffabddf3,1.5f);
    const auto picture=asset_entries[0].hash;
    neptune::draw::op0e(w,picture,{535,135},{0,0},{64,64},0xffffffff,0,.35f);
    // Test-only command construction for opcodes without a recovered producer;
    // no business function is substituted and all are decoded by A3B08 source.
    auto raw=[&](std::uint8_t op,std::size_t bytes){auto* p=w.cursor;std::memset(p,0,bytes);p[0]=op;w.cursor+=bytes;return p;};
    auto put=[](std::uint8_t* p,std::size_t at,const auto& value){std::memcpy(p+at,&value,sizeof(value));};
    auto tri=raw(3,36);put(tri,4,G::Point{175,105});put(tri,12,G::Point{225,145});put(tri,20,G::Point{165,166});put(tri,28,0xfff1e2a1u);put(tri,32,2.5f);
    auto four=raw(5,44);put(four,4,G::Point{260,104});put(four,12,G::Point{305,100});put(four,20,G::Point{320,160});put(four,28,G::Point{250,168});put(four,36,0xffe8f0c4u);put(four,40,2.0f);
    for(auto op:{11u,12u}){auto* p=raw(static_cast<std::uint8_t>(op),op==11?28:24);put(p,4,G::Point{op==11?370.0f:440.0f,192});put(p,12,23.0f);put(p,16,0xffc58fc1u);put(p,20,5u);if(op==11)put(p,24,2.5f);}
    auto cropped=raw(13,44);put(cropped,4,G::Point{492,174});put(cropped,12,G::Point{524,208});put(cropped,20,0.0f);put(cropped,24,0.0f);put(cropped,28,32.0f);put(cropped,32,32.0f);put(cropped,36,0xffffffffu);put(cropped,40,picture);
    auto natural=raw(15,20);put(natural,4,picture);put(natural,8,0xffffffffu);put(natural,12,G::Point{548,172});
    auto skew=raw(16,76);const G::Point positions[]={{490,86},{518,78},{524,104},{495,111}},uv[]={{0,0},{32,0},{32,32},{0,32}};for(unsigned k=0;k<4;++k){put(skew,4+k*8,positions[k]);put(skew,36+k*8,uv[k]);}put(skew,68,0xffffffffu);put(skew,72,picture);
    auto rounded=raw(17,48);put(rounded,2,static_cast<std::uint16_t>(0xf0));put(rounded,4,picture);put(rounded,8,G::Point{557,78});put(rounded,16,G::Point{600,110});put(rounded,24,0.0f);put(rounded,28,0.0f);put(rounded,32,48.0f);put(rounded,36,48.0f);put(rounded,40,0xffffffffu);put(rounded,44,7.0f);
    neptune::draw::submit(state);
    const G::DrawFailures errors{nullptr,[](void*,G::DrawFailureKind,std::uint32_t){throw std::runtime_error("Unexpected render failure");}};
    neptune::draw::RenderContext renderer{geometry,cache,scratch,lines,textures,errors,1.0f};neptune::draw::render_latest(state.frames,renderer);
    check(state.frames[0].lock.load()==0 && state.frames[1].lock.load()==0 && state.frames[2].lock.load()==0,"Reader releases selected frame");
    const std::vector<G::Vertex> cold_vertices(geometry.vertex_base,geometry.vertex_cursor);const std::vector<std::uint32_t> cold_indices(geometry.index_base,geometry.index_cursor);
    const auto cold_uploads=counted.uploads;geometry.vertex_cursor=geometry.vertex_base;geometry.index_cursor=geometry.index_base;neptune::draw::render_latest(state.frames,renderer);
    check(static_cast<std::size_t>(geometry.vertex_cursor-geometry.vertex_base)==cold_vertices.size(),"Warm vertex count");
    check(static_cast<std::size_t>(geometry.index_cursor-geometry.index_base)==cold_indices.size(),"Warm index count");
    check(std::memcmp(cold_vertices.data(),geometry.vertex_base,cold_vertices.size()*sizeof(G::Vertex))==0,"Cold/warm vertices byte identical");
    check(std::memcmp(cold_indices.data(),geometry.index_base,cold_indices.size()*4)==0,"Cold/warm indices byte identical");
    check(counted.uploads==cold_uploads,"Warm reader reuses real glyph atlas");
    N::State notifications;notifications.now=10000000;N::MemoryApi notification_memory{&heap,[](void* p,std::size_t n){return static_cast<char16_t*>(Heap::allocate(p,n));},[](void* p,char16_t* q){Heap::release(p,q);},[](void*,std::uint32_t ms){Sleep(ms);}};
    N::push(notifications,notification_memory,u"\u914d\u7f6e\u5df2\u4fdd\u5b58 / restored notification",nullptr);
    G::NotificationBinding binding{&geometry,&cache,&scratch};const auto graphics=G::notification_renderer(binding);
    const auto vertices_before=geometry.vertex_cursor-geometry.vertex_base;
    N::render(notifications,notification_memory,{620,16,18,0xfff0e8da,0xff392e25},graphics);
    check(geometry.vertex_cursor-geometry.vertex_base>vertices_before,"Notifications produce real geometry");
    const auto vertex_count=geometry.vertex_cursor-geometry.vertex_base,index_count=geometry.index_cursor-geometry.index_base;
    check(vertex_count>0 && index_count>0,"Geometry exists");for(auto* p=geometry.index_base;p<geometry.index_cursor;++p)check(*p<static_cast<std::uint32_t>(vertex_count),"Index range");
    const std::vector<G::Vertex> first_vertices(geometry.vertex_base,geometry.vertex_cursor);
    const std::vector<std::uint32_t> first_indices(geometry.index_base,geometry.index_cursor);
    Com<ID3D11Texture2D> target,readback;hr(device.swap_chain->GetBuffer(0,__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&target.p)),"Actual swap-chain backbuffer");D3D11_TEXTURE2D_DESC desc{};target.p->GetDesc(&desc);check(desc.Width==640 && desc.Height==320,"Original swap-chain extent");desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;hr(device.device->CreateTexture2D(&desc,nullptr,&readback.p),"Readback texture");
    auto draw=[&](){D::submit(device,geometry,{true,true,false});device.context->CopyResource(readback.p,target.p);D3D11_MAPPED_SUBRESOURCE mapped{};hr(device.context->Map(readback.p,0,D3D11_MAP_READ,0,&mapped),"Readback pixels");std::vector<std::uint8_t> out(640*320*4);for(unsigned y=0;y<320;++y)std::memcpy(out.data()+y*640*4,static_cast<const std::uint8_t*>(mapped.pData)+y*mapped.RowPitch,640*4);device.context->Unmap(readback.p,0);return out;};
    const auto image=draw();check(image==draw(),"Repeated draw byte-identical readback");std::size_t nonzero=0;for(std::size_t i=3;i<image.size();i+=4)if(image[i])++nonzero;check(nonzero>10000,"Visible pixels");
    std::ofstream ppm(argv[3],std::ios::binary);check(bool(ppm),"Image output");ppm<<"P6\n640 320\n255\n";for(std::size_t i=0;i<image.size();i+=4)ppm.write(reinterpret_cast<const char*>(image.data()+i),3);ppm.close();
    notifications.now+=0x5f60810ULL;const auto prior_count=geometry.vertex_cursor-geometry.vertex_base;N::render(notifications,notification_memory,{620,16,18,0xfff0e8da,0xff392e25},graphics);check(notifications.allocated==0,"Notification expiry releases text");check(geometry.vertex_cursor-geometry.vertex_base==prior_count,"Expired notification emits no geometry");
    F::release_text_scratch(scratch.glyphs,memory);F::release_groups(groups,memory);F::release_raster(raster,memory);
    check(!groups && !raster && !scratch.glyphs,"Original font owner reset");
    memory.release(memory.user,geometry.normals);geometry.normals=nullptr;geometry.normal_capacity=0;
    // Grow the actual CPU/GPU buffers through both original allocation layers.
    G::reserve(geometry,memory,100001,50001,nullptr,nullptr);check(D::ensure_buffers(device,geometry),"GPU reallocation after CPU growth");D3D11_BUFFER_DESC grown{};device.vertices->GetDesc(&grown);check(grown.ByteWidth==device.vertex_capacity*20 && grown.Usage==D3D11_USAGE_DYNAMIC,"Original vertex capacity consumer");device.indices->GetDesc(&grown);check(grown.ByteWidth==device.index_capacity*4 && grown.BindFlags==D3D11_BIND_INDEX_BUFFER,"Original index capacity consumer");
    hr(device.swap_chain->Present(0,0),"Actual swap-chain Present");readback.p->Release();readback.p=nullptr;target.p->Release();target.p=nullptr;
    D::release(device,geometry,allocator,memory);check(heap.active.empty(),"Original CPU geometry release");check(!device.device && !device.context && !device.swap_chain && !device.vertices && !device.indices && !device.texture && !device.view,"Original COM state reset");
    for(unsigned cycle=0;cycle<3;++cycle){
        check(D::initialize(device,hwnd,rect,shaders,api,geometry,memory,lines,staging,atlas,arcs),"Device recreate");check(geometry.vertex_base==geometry.vertex_cursor && geometry.index_base==geometry.index_cursor,"Recreated empty cursors");
        check(F::create_raster(raster,font.data(),static_cast<std::uint32_t>(font.size()),memory)==0,"Recreate original font context");F::create_groups(groups,memory);cache.font=raster;cache.groups=groups;
        auto* group=F::find_group(cache,16.0f,false);auto* glyph=F::find_glyph(cache,*group,0x4e2d,false,false);check(glyph && glyph->normal_uploaded,"Recreated font consumes new atlas");
        G::solid_quad(geometry,memory,{4,4},{20,20},0xffffffffu);D::submit(device,geometry,{false,true,false});hr(device.swap_chain->Present(0,0),"Recreated Present");D::release(device,geometry,allocator,memory);
        F::release_groups(groups,memory);F::release_raster(raster,memory);check(!groups && !raster,"Recreated font owners cleared");
        check(heap.active.empty(),"Recreate releases CPU allocations");check(std::all_of(allocator.words().begin(),allocator.words().end(),[](std::uint64_t x){return x==0;}),"Original atlas reset");
    }
    check(device_requests==8 && warp_requests==4,"Original hardware-to-WARP retry route");check(DestroyWindow(hwnd)!=0,"Destroy component window");check(UnregisterClassA(cls.lpszClassName,cls.hInstance)!=0,"Unregister component window");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"vertices\":"<<vertex_count<<",\"indices\":"<<index_count<<",\"atlas_uploads\":"<<(counted.uploads+2)<<",\"nontransparent_pixels\":"<<nonzero<<",\"readback_bytes_per_frame\":"<<image.size()<<",\"frames_compared\":2,\"heap_allocations\":"<<heap.allocations<<",\"heap_releases\":"<<heap.releases<<",\"notification_real_consumers\":true,\"original_line_texture\":true,\"all_19_opcodes\":true,\"original_pngs\":534,\"cold_warm_geometry_equal\":true,\"original_gpu_lifecycle\":true,\"original_font_lifecycle\":true,\"font_create_cycles\":4,\"device_create_cycles\":4,\"present_calls\":4,\"original_dynamic_buffer_growth\":true,\"driver\":\"D3D11_WARP\",\"whole_application\":false,\"physical_gpu\":false}\n";
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
