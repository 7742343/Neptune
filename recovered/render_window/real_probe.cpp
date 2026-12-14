// Private reconstruction test: actual window/D3D/font teardown and rebuild.
// The small test rectangle and text are controlled inputs, not the full app UI.
#include "render_window.hpp"
#include "../render_tail/render_tail.hpp"
#include "../render_metrics/render_metrics.hpp"
#include "../graphics_device/graphics_device.hpp"
#include "../font_lifetime/font_lifetime.hpp"
#include "../frame_window/frame_window.hpp"
#include "../resource_core/texture_lifetime.hpp"
#include <d3dcompiler.h>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>
namespace W=neptune::render_window;namespace O=neptune::render_options;namespace D=neptune::graphics;namespace G=neptune::geometry;namespace F=neptune::font;namespace R=neptune::resource_core;namespace T=neptune::render_tail;
namespace {
unsigned checks=0,writes=0,device_requests=0;
void check(bool value,const char* why){++checks;if(!value)throw std::runtime_error(why);}
template<class V>struct Com{V* p=nullptr;~Com(){if(p)p->Release();}};
neptune::frame::WindowState messages{};
LRESULT CALLBACK procedure(HWND w,UINT m,WPARAM p,LPARAM q){return neptune::frame::window_message(messages,neptune::frame::windows_messages(),reinterpret_cast<std::uintptr_t>(w),m,p,q);}
void fail(void*,std::uint8_t code,std::uint32_t){throw std::runtime_error("Original window failure "+std::to_string(code));}
struct Heap {
 std::map<void*,std::size_t> active;unsigned allocations=0,releases=0;
 static void* allocate(void* p,std::size_t n){auto& h=*static_cast<Heap*>(p);auto* value=HeapAlloc(GetProcessHeap(),0,n);if(!value)throw std::bad_alloc();std::memset(value,0xa5,n);h.active.emplace(value,n);++h.allocations;return value;}
 static void release(void* p,void* v){if(!v)return;auto& h=*static_cast<Heap*>(p);check(h.active.erase(v)==1,"Known allocation");check(HeapFree(GetProcessHeap(),0,v)!=0,"HeapFree");++h.releases;}
 static void error(void*,const char* why){throw std::runtime_error(why);}
 F::RasterMemory api(){return {this,allocate,release,error};}
 ~Heap(){for(auto& p:active)HeapFree(GetProcessHeap(),0,p.first);}
};
struct Policy final:R::FailurePolicy {void fail(const R::Failure&)override{throw std::runtime_error("Atlas failure");}};
std::vector<std::uint8_t> read(const char* path){std::ifstream f(path,std::ios::binary);check(bool(f),"Input file");return {(std::istreambuf_iterator<char>(f)),{}};}
void shader(const std::string& path,const char* target,ID3DBlob** out){const auto bytes=read(path.c_str());Com<ID3DBlob> errors;const auto hr=D3DCompile(bytes.data(),bytes.size(),path.c_str(),nullptr,nullptr,"main",target,0,0,out,&errors.p);if(FAILED(hr)&&errors.p)std::cerr<<static_cast<const char*>(errors.p->GetBufferPointer());check(SUCCEEDED(hr),"Original HLSL");}
HRESULT WINAPI create_device(IDXGIAdapter* a,D3D_DRIVER_TYPE t,HMODULE m,UINT flags,const D3D_FEATURE_LEVEL* levels,UINT count,UINT sdk,const DXGI_SWAP_CHAIN_DESC* swap,IDXGISwapChain** chain,ID3D11Device** device,D3D_FEATURE_LEVEL* selected,ID3D11DeviceContext** context){++device_requests;if(t!=D3D_DRIVER_TYPE_WARP)return E_INVALIDARG;return D3D11CreateDeviceAndSwapChain(a,t,m,flags,levels,count,sdk,swap,chain,device,selected,context);}
bool write(void* p,const char* key,const void* bytes,std::uint32_t count){++writes;return RegSetValueExA(static_cast<HKEY>(p),key,0,REG_BINARY,static_cast<const BYTE*>(bytes),count)==ERROR_SUCCESS;}
}
int main(int argc,char** argv){try{
 check(argc==3,"font.ttf shader_directory");char host[256]{};DWORD length=sizeof(host);check(GetComputerNameA(host,&length)&&std::strcmp(host,"PC-20260922EB2")==0,"Verified EB2 only");
 const auto font=read(argv[1]);check(font.size()==9268740,"Original font");Com<ID3DBlob> vs,ps;shader(std::string(argv[2])+"\\ui_vertex.hlsl","vs_4_0",&vs.p);shader(std::string(argv[2])+"\\ui_pixel.hlsl","ps_4_0",&ps.p);
 const D::ShaderCode shaders{{static_cast<const std::uint8_t*>(vs.p->GetBufferPointer()),vs.p->GetBufferSize()},{static_cast<const std::uint8_t*>(ps.p->GetBufferPointer()),ps.p->GetBufferSize()}};
 const std::string key_path="SOFTWARE\\NeptuneRecoveryTests\\Rebuild-"+std::to_string(GetCurrentProcessId());HKEY key;DWORD disposition;check(RegCreateKeyExA(HKEY_CURRENT_USER,key_path.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&key,&disposition)==ERROR_SUCCESS&&disposition==REG_CREATED_NEW_KEY,"Own isolated key");
 Heap heap;const auto memory=heap.api();Policy policy;R::BitmapAtlasAllocator allocator(policy);D::State graphics{};D::AtlasView atlas(graphics,allocator);D::ArcTables arcs{};G::Buffers geometry{};G::Point path[1440]{};geometry.path=path;G::LineTextures lines{};std::uint32_t staging[1024]{};
 R::TextureSlot* textures=nullptr;F::RasterContext* raster=nullptr;F::FontGroup* groups=nullptr;G::TextScratch scratch{};scratch.now=10000000;scratch.clock_divisor=10000;
 W::Window window{nullptr,GetModuleHandleA(nullptr),procedure};const auto system=W::windows_system();const W::Failure failure{nullptr,fail};O::State options{};std::memcpy(options.resolution.data(),u"0000x0000",20);options.maximum_frequency=60;options.fps_limit=options.edit_fps_limit=60;
 auto api=D::windows_system();api.create_device=create_device;unsigned builds=0,requested=0;std::vector<std::uint64_t> image_hashes;
 auto cleanup=[&](){R::release_texture_slots(textures,memory);D::release(graphics,geometry,allocator,memory);W::close(window,system,failure);F::release_groups(groups,memory);F::release_raster(raster,memory);check(!window.handle&&!graphics.device&&!graphics.swap_chain&&!raster&&!groups,"All rebuild owners released");MSG message;check(!PeekMessageA(&message,nullptr,WM_QUIT,WM_QUIT,PM_REMOVE),"Original rebuild drain consumed own WM_QUIT");};
 for(unsigned cycle=0;cycle<5;++cycle){
  cleanup();W::register_class(window,system,failure);const RECT rectangle{20,20,660,500};
  neptune::render_metrics::State metrics;neptune::render_metrics::dimensions(metrics,{rectangle.left,rectangle.top,rectangle.right,rectangle.bottom});
  check(F::create_raster(raster,font.data(),static_cast<std::uint32_t>(font.size()),memory)==0,"Recreate original font");F::create_groups(groups,memory);
  F::FontCache cache{groups,raster,staging,memory,&atlas};neptune::render_metrics::font_heights(metrics,cache);
  for(unsigned i=0;i<4;++i){const auto* group=F::find_group(cache,metrics.font_sizes[i],true);check(group&&metrics.line_heights[i]==neptune::frame::ceiling(group->vertical.ascender),"Original four font groups and ascender heights");}
  W::create(window,rectangle,options,system,failure);RECT actual{};check(GetClientRect(window.handle,&actual)&&actual.right==640&&actual.bottom==480,"Actual recreated client size");
  const auto extended=static_cast<std::uint32_t>(GetWindowLongPtrA(window.handle,GWL_EXSTYLE));check((extended&(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT))==(options.transparent?(WS_EX_TOPMOST|WS_EX_LAYERED|WS_EX_TRANSPARENT):options.topmost?WS_EX_TOPMOST:0),"Original actual extended styles");
  check(options.edit_topmost==options.topmost&&options.edit_transparent==options.transparent&&std::char_traits<char16_t>::compare(options.resolution.data(),u"640x480",8)==0,"Original option initialization");
  check(D::initialize(graphics,window.handle,rectangle,shaders,api,geometry,memory,lines,staging,atlas,arcs),"Recreate original graphics pipeline");R::create_texture_slots(textures,memory);
  G::text(geometry,cache,scratch,{20,20},0xffffffffu,0xff000000u,0,metrics.font_sizes[3],u"Neptune / 窗口重建",0,0);check(geometry.vertex_cursor>geometry.vertex_base,"Original font produces geometry");D::submit(graphics,geometry,{bool(options.transparent),true,false});
  {Com<ID3D11Texture2D> back,copy;check(SUCCEEDED(graphics.swap_chain->GetBuffer(0,__uuidof(ID3D11Texture2D),reinterpret_cast<void**>(&back.p))),"Actual backbuffer");D3D11_TEXTURE2D_DESC desc;back.p->GetDesc(&desc);desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;check(SUCCEEDED(graphics.device->CreateTexture2D(&desc,nullptr,&copy.p)),"Readback texture");graphics.context->CopyResource(copy.p,back.p);D3D11_MAPPED_SUBRESOURCE mapped{};check(SUCCEEDED(graphics.context->Map(copy.p,0,D3D11_MAP_READ,0,&mapped)),"Pixel readback");std::uint64_t hash=1469598103934665603ull;std::size_t bright=0;for(unsigned y=0;y<480;++y){const auto* row=static_cast<const unsigned char*>(mapped.pData)+y*mapped.RowPitch;for(unsigned x=0;x<640*4;++x){hash=(hash^row[x])*1099511628211ull;if(x%4!=3)bright+=row[x]>200;}}graphics.context->Unmap(copy.p,0);check(bright>100,"Recreated font pixels visible");image_hashes.push_back(hash);}
  T::State pace;T::WindowsContext native{window.handle,graphics.swap_chain,graphics.device,1,1,nullptr,nullptr,0};const auto result=T::present_and_pace(pace,T::windows_system(native));check(result.presented&&!result.device_lost,"Recovered real Present after rebuild");++builds;
  if(cycle==0)options.edit_topmost=1;
  if(cycle==1)options.edit_transparent=1;
  if(cycle==2){options.edit_topmost=0;check(!O::commit(options,640,480,{key,write})&&options.edit_topmost==1,"Transparent window blocks topmost-off without rebuild");options.edit_transparent=0;}
  if(cycle==3)options.edit_topmost=0;
  if(cycle<4){check(O::commit(options,640,480,{key,write}),"Original option requested actual rebuild");++requested;}
 }
 check(image_hashes[0]==image_hashes[1]&&image_hashes[1]==image_hashes[3]&&image_hashes[3]==image_hashes[4],"Opaque glyph pixels survive repeated original rebuilds");cleanup();F::release_text_scratch(scratch.glyphs,memory);check(heap.active.empty(),"No owned CPU allocations remain");check(UnregisterClassA("Neptune",window.instance)!=0,"Own class unregistered");RegCloseKey(key);check(RegDeleteTreeA(HKEY_CURRENT_USER,key_path.c_str())==ERROR_SUCCESS,"Own temporary key deleted");
 std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"window_graphics_font_builds\":"<<builds<<",\"option_triggered_rebuilds\":"<<requested<<",\"registry_writes\":"<<writes<<",\"gpu_readbacks\":"<<image_hashes.size()<<",\"device_creation_requests\":"<<device_requests<<",\"heap_allocations\":"<<heap.allocations<<",\"heap_releases\":"<<heap.releases<<",\"original_close_message_consumer\":true,\"driver\":\"D3D11_WARP\",\"controlled_rectangle_and_text\":true,\"whole_application\":false}\n";return 0;
}catch(const std::exception& e){std::cerr<<"Failed after "<<checks<<" checks: "<<e.what()<<" Win32="<<GetLastError()<<'\n';return 1;}}
